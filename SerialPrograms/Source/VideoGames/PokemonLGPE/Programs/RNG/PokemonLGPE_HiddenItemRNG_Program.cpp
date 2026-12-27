/*  LGPE Hidden Item RNG - Program
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stdint.h>
#include <algorithm>
#include <atomic>
#include <string>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/OCR/OCR_PaddleOCR.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "ML/Inference/ML_PaddleOCRPipeline.h"
#include "NintendoSwitch/NintendoSwitch_Settings.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "NintendoSwitch/Programs/DateSpam/NintendoSwitch_HomeToDateTime.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_AnyGame.h"
#include "VideoGames/PokemonLGPE/Commands/PokemonLGPE_DateSpam.h"
#include "VideoGames/PokemonLGPE/Programs/PokemonLGPE_GameEntry.h"
#include "PokemonLGPE_HiddenItemRNG_Program.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLGPE{

using AIPlaysAll::ClaudePlays::ScreenThumb;
using AIPlaysAll::ClaudePlays::screen_thumb;
using AIPlaysAll::ClaudePlays::thumb_difference;


HiddenItemRNG_Descriptor::HiddenItemRNG_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonLGPE:HiddenItemRNG",
        Pokemon::STRING_POKEMON + " LGPE", "Hidden Item RNG",
        "",
        "Calculate when a hidden item in Cerulean Cave is a Master Ball, and pick it up then.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::SpecializedController,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct HiddenItemRNG_Descriptor::Stats : public StatsTracker{
    Stats()
        : texts(m_stats["Texts"])
        , restarts(m_stats["Restarts"])
        , days(m_stats["Days Skipped"])
        , items(m_stats["Items"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Texts");
        m_display_order.emplace_back("Restarts", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Days Skipped", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Items", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& texts;
    std::atomic<uint64_t>& restarts;
    std::atomic<uint64_t>& days;
    std::atomic<uint64_t>& items;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> HiddenItemRNG_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


HiddenItemRNG::HiddenItemRNG()
    : HOW_TO(
        "<b>How it works:</b><br>Only a partner that is asleep shows the numbers of the game. Teach it Rest, let it "
        "use Rest in a battle against a trainer, and win while it still sleeps."
        "<br>1. Save on the upper floor of your home, where nobody walks around, and run the step \"Find the numbers\". "
        "It restarts the game and reads some 90 times how the partner sleeps, which takes about ten minutes."
        "<br>2. Walk to Cerulean Cave without closing the game and without waking up the partner. Use a Max Repel, "
        "stand right in front of a hidden item (the tail of the partner wags near one), and run the step \"Pick up "
        "the item\"."
        "<br>Hold one Joy-Con (right) in the game. Not tested on a console yet."
    )
    , STEP(
        "<b>Step:</b>",
        {
            {Step::FIND_NUMBERS,    "find",     "1. Find the numbers (at home)"},
            {Step::PICK_UP,         "pick-up",  "2. Pick up the item (in front of it)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Step::FIND_NUMBERS
    )
    , LANGUAGE(
        "<b>Game Language:</b>",
        LanguageSet{
            Language::English,
            Language::Japanese,
            Language::Spanish,
            Language::French,
            Language::German,
            Language::Italian,
            Language::Korean,
            Language::ChineseSimplified,
            Language::ChineseTraditional,
        },
        LockMode::LOCK_WHILE_RUNNING
    )
    , NUMBERS(
        false,
        "<b>Numbers of the Game:</b><br>The program fills this in. It holds until the game is closed.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "0123456789abcdef-0123456789abcdef"
    )
    , PEACEFUL_TEXT(
        false,
        "<b>Text for \"Sleeping Peacefully\":</b><br>The program fills this in: of the two texts about the sleep "
        "the one that is not the deep sleep.",
        LockMode::LOCK_WHILE_RUNNING,
        "", ""
    )
    , RANGE(
        "<b>Search Range:</b><br>How many numbers the game may have used on the way to the item. More takes a few "
        "texts more.",
        LockMode::LOCK_WHILE_RUNNING,
        1000000, 1000, (uint32_t)HiddenItemHunt::MAX_RANGE
    )
    , SKIP_DAYS(
        "<b>Skip Days:</b><br>Set the date of the console ahead when the Master Ball is far away. One day uses about "
        "130 numbers, one text only two.",
        LockMode::LOCK_WHILE_RUNNING, true
    )
    , LEAD(
        "<b>Numbers until the Item:</b><br>How many numbers the game uses from the last text until it chooses the "
        "item. If you got another item, look in the log: it lists what each value would have given.",
        LockMode::LOCK_WHILE_RUNNING,
        2, 0, 50
    )
    , FIX_TIME_WHEN_DONE(
        "<b>Fix Time when Done:</b><br>Fix the time after the program finishes.",
        LockMode::UNLOCK_WHILE_RUNNING, false
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATION_NUMBERS("Numbers Found", true, true)
    , NOTIFICATION_ITEM("Item Picked Up", true, true, ImageAttachmentMode::JPG)
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_NUMBERS,
        &NOTIFICATION_ITEM,
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(STEP);
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(NUMBERS);
    PA_ADD_OPTION(PEACEFUL_TEXT);
    PA_ADD_OPTION(RANGE);
    PA_ADD_OPTION(SKIP_DAYS);
    PA_ADD_OPTION(LEAD);
    PA_ADD_OPTION(FIX_TIME_WHEN_DONE);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}


namespace{


//  From this difference on it is another picture. (The background of a menu
//  moves a bit.)
constexpr double OTHER_SCREEN = 0.10;

//  The menu of the game, with "Play with Pikachu/Eevee" above the row of the
//  others. Knows nothing of numbers: it only opens the partner and reads. The
//  screens of the game and of the menu are learned while playing, so that A is
//  never pressed in front of the item by accident.
class PartnerMenu{
public:
    using Kind = SleepTextSorter::Kind;

    PartnerMenu(
        SingleSwitchProgramEnvironment& env, JoyconContext& context,
        Language language, PartnerCursor& cursor
    )
        : m_env(env)
        , m_context(context)
        , m_language(language)
        , m_cursor(cursor)
    {}

    //  The two texts so far.
    const SleepTextSorter& sorter() const{ return m_sorter; }

    //  Waits until the game is on the screen and stands still: not black, and
    //  not fading in.
    void wait_until_still(){
        ScreenThumb before = look();
        const WallClock until = current_time() + 10000ms;
        while (current_time() < until){
            m_context.wait_for(300ms);
            ScreenThumb now = look();
            const bool still = !is_dark(now) && thumb_difference(now, before) < OTHER_SCREEN / 2;
            before = std::move(now);
            if (still){
                break;
            }
        }
    }

    //  Closes what is open. (B does nothing in the game itself.)
    void to_field(){
        for (int c = 0; c < 5; c++){
            pbf_press_button(m_context, BUTTON_B, 200ms, 600ms);
        }
        m_context.wait_for_all_requests();
        m_open = false;
        m_field = look();
    }

    //  The same, and then the game has to look as it did before.
    bool back_to_field(){
        const ScreenThumb before = m_field;
        const WallClock until = current_time() + 20000ms;
        do{
            to_field();
            if (thumb_difference(m_field, before) < 2 * OTHER_SCREEN){
                return true;
            }
        }while (current_time() < until);
        m_field = before;
        return false;
    }

    //  The menu, with the cursor where the game puts it.
    bool open_menu(){
        if (!m_learned && !learn_menu()){
            m_env.log_warning("The menu does not open.");
            return false;
        }
        if (m_open && m_opened){
            return true;
        }
        if (press_x() && thumb_difference(m_menu, m_opened_menu) < 2 * OTHER_SCREEN){
            return true;
        }
        m_open = false;
        m_env.log_warning("The menu does not open.");
        return false;
    }

    //  Opens the partner, reads the text, and goes back to the menu. Once:
    //  anything but FIRST and SECOND means that there was no such text.
    Kind read_text(){
        if (!at_menu() && !open_menu()){
            to_field();
            return Kind::NONE;
        }
        const bool up =
            m_cursor.way == PartnerCursor::Way::ALWAYS_UP ||
            (m_cursor.way == PartnerCursor::Way::UP_ONCE && m_opened);
        if (up){
            pbf_move_joystick(m_context, {0, +1}, 160ms, 340ms);
            m_context.wait_for_all_requests();
            //  (Another part of the menu is lit now.)
            m_menu = look();
        }
        m_opened = false;
        pbf_press_button(m_context, BUTTON_A, 160ms, 340ms);
        m_context.wait_for_all_requests();

        const Kind kind = wait_for_text();
        if (kind != Kind::FIRST && kind != Kind::SECOND){
            if (!m_cursor.works){
                //  Perhaps the menu remembers where it was, or it does not.
                other_way();
            }
            to_field();
            return kind;
        }
        if (!m_cursor.works){
            m_kinds.emplace_back(kind);
            if (m_kinds.size() == KINDS_TO_KNOW){
                if (std::count(m_kinds.end() - KINDS_THE_SAME, m_kinds.end(), kind) == KINDS_THE_SAME){
                    //  The text of another part of the menu, or an awake partner.
                    m_env.log("The same text every time: \"" + (kind == Kind::FIRST ? m_sorter.first() : m_sorter.second()) + "\"", COLOR_RED);
                    other_way();
                    to_field();
                    return Kind::OTHER;
                }
                m_cursor.works = true;
            }
        }
        back_to_menu();
        return kind;
    }

    //  Closes the menu and presses A in front of the item. What the game says.
    std::string pick_up(){
        for (int c = 0; c < 4 && at_menu(); c++){
            pbf_press_button(m_context, BUTTON_B, 120ms, 80ms);
            m_context.wait_for_all_requests();
            const WallClock until = current_time() + 2000ms;
            while (at_menu() && current_time() < until){
                m_context.wait_for(50ms);
            }
        }
        m_open = false;
        //  An A while the menu is still closing is lost, or worse.
        const WallClock until = current_time() + 3000ms;
        while (thumb_difference(look(), m_field) > OTHER_SCREEN && current_time() < until){
            m_context.wait_for(50ms);
        }
        std::string text;
        for (int c = 0; c < 3 && text.empty(); c++){
            pbf_press_button(m_context, BUTTON_A, 100ms, 1400ms);
            m_context.wait_for_all_requests();
            text = lower_text();
        }
        return text;
    }

private:
    ScreenThumb look(){
        const VideoSnapshot snapshot = m_env.console.video().snapshot();
        return snapshot ? screen_thumb(*snapshot.frame) : ScreenThumb();
    }
    static bool is_dark(const ScreenThumb& thumb){
        uint64_t sum = 0;
        for (const uint8_t cell : thumb.cells){
            sum += cell;
        }
        return sum <= 12 * thumb.cells.size();
    }

    //  The menu is on the screen, and not the game.
    bool at_menu(){
        if (!m_open){
            return false;
        }
        const ScreenThumb now = look();
        const double menu = thumb_difference(now, m_menu);
        return menu < 2 * OTHER_SCREEN && menu < thumb_difference(now, m_field);
    }

    //  X, until something else than the game stands still on the screen.
    bool press_x(){
        m_open = false;
        for (int c = 0; c < 3; c++){
            pbf_press_button(m_context, BUTTON_X, 160ms, 340ms);
            m_context.wait_for_all_requests();
            ScreenThumb before = look();
            const WallClock until = current_time() + 3000ms;
            while (current_time() < until){
                m_context.wait_for(200ms);
                ScreenThumb now = look();
                const bool stands_still = thumb_difference(now, before) < OTHER_SCREEN / 2;
                before = std::move(now);
                if (stands_still && thumb_difference(before, m_field) > OTHER_SCREEN){
                    m_menu = before;
                    m_open = true;
                    m_opened = true;
                    return true;
                }
            }
        }
        return false;
    }

    //  How the menu looks. When a text was still on the screen, what comes
    //  after it is the game itself, and A would pick up the item there. So
    //  that is asked too: B closes the menu, and X brings it back.
    bool learn_menu(){
        for (int c = 0; c < 3; c++){
            to_field();
            if (!press_x()){
                continue;
            }
            const ScreenThumb menu = m_menu;
            m_open = false;
            pbf_press_button(m_context, BUTTON_B, 160ms, 340ms);
            m_context.wait_for_all_requests();
            const WallClock until = current_time() + 3000ms;
            while (thumb_difference(look(), m_field) > OTHER_SCREEN && current_time() < until){
                m_context.wait_for(100ms);
            }
            if (thumb_difference(look(), m_field) > OTHER_SCREEN || !press_x()){
                continue;
            }
            if (thumb_difference(m_menu, menu) < OTHER_SCREEN){
                m_opened_menu = menu;
                m_learned = true;
                //  What is written there is not a text of the partner.
                m_menu_lines = lower_lines();
                return true;
            }
        }
        m_open = false;
        return false;
    }

    void back_to_menu(){
        int presses = 0;
        while (presses < 6){
            //  The first ones only close what the partner says: nothing to
            //  wait for, once it is known how many those are.
            presses++;
            const bool last = presses >= m_presses_back;
            pbf_press_button(m_context, BUTTON_B, 160ms, 340ms);
            m_context.wait_for_all_requests();
            const WallClock until = current_time() + (last ? 2000ms : 200ms);
            do{
                if (at_menu()){
                    m_presses_back = presses;
                    return;
                }
                if (thumb_difference(look(), m_field) < OTHER_SCREEN){
                    //  One menu further than that.
                    m_open = false;
                    m_presses_back = 1;
                    return;
                }
                m_context.wait_for(100ms);
            }while (current_time() < until);
        }
        m_presses_back = 1;
        to_field();
    }

    //  Another way to the partner, with new texts. All of them tried, and the
    //  same text again: that is what the partner says.
    void other_way(){
        const std::string text = m_sorter.first();
        if (!text.empty() && m_kinds.size() == KINDS_TO_KNOW){
            for (const std::string& before : m_cursor.same_texts){
                if (text_likeness(text, before) > 0.8){
                    OperationFailedExceptionWithScreenshot::fire(
                        ErrorReportMode::NO_ERROR_REPORT,
                        "The partner says the same every time: \"" + text + "\". Is it asleep?",
                        m_env.console
                    );
                }
            }
            m_cursor.same_texts.emplace_back(text);
        }
        m_cursor.next();
        m_sorter = SleepTextSorter();
        m_kinds.clear();
    }

    //  The lines in the lower part of the screen, without those of the menu.
    std::vector<std::string> lower_lines(){
        std::vector<std::string> lines;
        const VideoSnapshot snapshot = m_env.console.video().snapshot();
        if (!snapshot){
            return lines;
        }
        const ImageViewRGB32 part = extract_box_reference(*snapshot.frame, ImageFloatBox(0.04, 0.62, 0.92, 0.36));
        for (const ML::PaddleOCRTextResult& found
            : OCR::ensure_paddle_ocr_instance(m_language).detect_and_recognize(m_language, part)
        ){
            bool menu = false;
            for (const std::string& line : m_menu_lines){
                menu = menu || text_likeness(line, found.text) > 0.8;
            }
            if (!menu){
                lines.emplace_back(found.text);
            }
        }
        return lines;
    }
    std::string lower_text(){
        std::string text;
        for (const std::string& line : lower_lines()){
            text += text.empty() ? line : " " + line;
        }
        return text;
    }

    //  The game writes letter by letter: a text counts when it stays the same.
    Kind wait_for_text(){
        std::string last;
        WallClock since = current_time();
        const WallClock until = since + 10000ms;
        Kind kind = Kind::NONE;
        while (current_time() < until){
            m_context.wait_for(100ms);
            const std::string text = lower_text();
            const WallClock now = current_time();
            if (text.empty() || text_likeness(text, last) < 0.97){
                last = text;
                since = now;
                continue;
            }
            if (now - since < 500ms){
                continue;
            }
            const bool both = m_sorter.both_seen();
            const bool any = !m_sorter.first().empty();
            const Kind next = m_sorter.add(text);
            if (next == Kind::FIRST || next == Kind::SECOND){
                if (!any || (!both && m_sorter.both_seen())){
                    m_env.log("The partner: \"" + text + "\"", COLOR_BLUE);
                }
                return next;
            }
            if (next == Kind::OTHER && kind != Kind::OTHER){
                m_env.log("Not a text about the sleep: \"" + text + "\"", COLOR_RED);
            }
            kind = next;
        }
        return kind;
    }

private:
    //  So many texts tell whether this is the partner: not when the last ones
    //  are all the same.
    static constexpr size_t KINDS_TO_KNOW = 12;
    static constexpr int KINDS_THE_SAME = 10;

    SingleSwitchProgramEnvironment& m_env;
    JoyconContext& m_context;
    Language m_language;
    PartnerCursor& m_cursor;
    SleepTextSorter m_sorter;
    //  The texts since the way to the partner is a new one.
    std::vector<Kind> m_kinds;

    ScreenThumb m_field;
    //  The menu when it was just opened, and as it was when last seen.
    ScreenThumb m_opened_menu;
    ScreenThumb m_menu;
    std::vector<std::string> m_menu_lines;
    bool m_learned = false;
    bool m_open = false;
    //  Nothing was pressed in the menu yet.
    bool m_opened = false;
    //  B this many times from the partner to the menu.
    int m_presses_back = 1;
};


//  A few texts more, and a search again, before the game is started anew.
constexpr size_t TEXTS_MORE = 8;
constexpr size_t MAX_TEXTS = 104;
//  (Two of them can go to finding the way to the partner in the menu.)
constexpr size_t MAX_STARTS = 8;
constexpr size_t MAX_MISSES = 5;

const char* const NO_TEXT =
    "The text about the sleep of the partner does not come. Is the partner asleep, is the game language right, "
    "and is the game not in a menu?";


}


void PartnerCursor::next(){
    way = way == Way::UP_ONCE ? Way::ALWAYS_UP : way == Way::ALWAYS_UP ? Way::NEVER_UP : Way::UP_ONCE;
    works = false;
}


int HiddenItemRNG::first_is_peaceful(const SleepTextSorter& sorter) const{
    const int words = sorter.first_is_peaceful();
    if (words >= 0){
        return words;
    }
    const std::string kept = PEACEFUL_TEXT;
    if (kept.empty() || sorter.first().empty()){
        return -1;
    }
    const double first = text_likeness(kept, sorter.first());
    return sorter.both_seen()
        ? (first >= text_likeness(kept, sorter.second()) ? 1 : 0)
        : (first >= 0.8 ? 1 : 0);
}


void HiddenItemRNG::find_numbers(SingleSwitchProgramEnvironment& env, JoyconContext& context){
    using Kind = SleepTextSorter::Kind;
    HiddenItemRNG_Descriptor::Stats& stats = env.current_stats<HiddenItemRNG_Descriptor::Stats>();

    TextSearchOptions options;
    options.max_start = 2;
    options.max_steps = 6000000;
    options.stop = [&]{ return context.cancelled(); };

    m_cursor = PartnerCursor();
    size_t misses = 0;
    for (size_t start = 0; start < MAX_STARTS; start++){
        if (start != 0){
            env.log("Starting the game again.");
            stats.restarts++;
            env.update_stats();
        }
        while (true){
            pbf_press_button(context, BUTTON_HOME, 200ms, 2000ms);
            if (reset_game_from_home(env, env.console, context, 500ms)){
                break;
            }
            stats.errors++;
            env.update_stats();
        }

        PartnerMenu partner(env, context, LANGUAGE, m_cursor);
        partner.wait_until_still();
        std::vector<bool> texts;
        TextSearchResult result;
        bool peaceful = true;
        bool missed = false;
        while (texts.size() < MAX_TEXTS && result.after.size() != 1){
            const Kind kind = partner.read_text();
            if (kind != Kind::FIRST && kind != Kind::SECOND){
                stats.errors++;
                env.update_stats();
                if (!texts.empty()){
                    //  A text that is missed puts all the others in the wrong place.
                    env.log("A text was not read, after " + std::to_string(texts.size()) + " of them.", COLOR_RED);
                    break;
                }
                if (++misses == MAX_MISSES){
                    OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::NO_ERROR_REPORT, NO_TEXT, env.console);
                }
                missed = true;
                continue;
            }
            misses = 0;
            stats.texts++;
            env.update_stats();
            if (missed){
                //  Perhaps the game said something before that was not read.
                env.log("Now the text is read. It has to be the first one of the game.");
                break;
            }
            texts.emplace_back(kind == Kind::FIRST);
            if (texts.size() < MIN_TEXTS || (texts.size() - MIN_TEXTS) % TEXTS_MORE != 0){
                continue;
            }

            env.log("Looking for the numbers, with " + std::to_string(texts.size()) + " texts...");
            //  (Not from the text that was kept: that can be one of another partner.)
            const int known = partner.sorter().first_is_peaceful();
            for (const bool first : {true, false}){
                if (known >= 0 && first != (known == 1)){
                    continue;
                }
                std::vector<bool> turned = texts;
                if (!first){
                    turned.flip();
                }
                result = find_state(turned, options);
                context.throw_if_cancelled();
                peaceful = first;
                if (!result.after.empty()){
                    break;
                }
            }
        }
        if (result.after.size() != 1){
            continue;
        }

        //  To be sure: the texts that come now have to be the right ones.
        env.log("Found. Reading some more texts to be sure.");
        HiddenItemHunt hunt(HiddenItemOptions(), result.after[0], 10);
        while (hunt.next() != HiddenItemHunt::Action::LOST && !hunt.sure()){
            const Kind kind = partner.read_text();
            if (kind != Kind::FIRST && kind != Kind::SECOND){
                stats.errors++;
                env.update_stats();
                break;
            }
            stats.texts++;
            env.update_stats();
            hunt.read((kind == Kind::FIRST) == peaceful);
        }
        if (!hunt.sure()){
            env.log("The next texts are other ones than expected.", COLOR_RED);
            continue;
        }

        partner.to_field();
        NUMBERS.set(state_to_text(hunt.state()));
        PEACEFUL_TEXT.set(peaceful ? partner.sorter().first() : partner.sorter().second());
        env.log("The numbers of the game: " + state_to_text(hunt.state()), COLOR_BLUE);
        env.log("Now walk to the item without closing the game, and run the step \"Pick up the item\".", COLOR_BLUE);
        send_program_notification(
            env, NOTIFICATION_NUMBERS,
            COLOR_GREEN,
            "The numbers of the game are known",
            {{"Next:", "Walk to the item without closing the game, and run the second step."}},
            ""
        );
        return;
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::NO_ERROR_REPORT,
        "The numbers were not found, in " + std::to_string(MAX_STARTS) + " starts of the game. Did you save where "
        "nobody walks around?",
        env.console
    );
}


namespace{

void skip_day(SingleSwitchProgramEnvironment& env, JoyconContext& context, PartnerMenu& partner){
    //  The same way as Pokemon Automation's Daily Item Farmer: the date only
    //  counts for the game while it looks for a partner to trade with.
    //  (Without the menu on the screen, the first A would pick up the item.)
    partner.to_field();
    if (!partner.open_menu()){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT,
            "The menu of the game does not open, so no day can be skipped.",
            env.console
        );
    }
    pbf_move_joystick(context, {+1, 0}, 100ms, 400ms);
    pbf_press_button(context, BUTTON_A, 200ms, 1000ms);
    pbf_press_button(context, BUTTON_A, 200ms, 2000ms); //  Black screen
    pbf_press_button(context, BUTTON_A, 200ms, 1000ms);
    pbf_press_button(context, BUTTON_A, 200ms, 1000ms);
    //  The link code: three times the same.
    pbf_press_button(context, BUTTON_A, 200ms, 100ms);
    pbf_press_button(context, BUTTON_A, 200ms, 100ms);
    pbf_press_button(context, BUTTON_A, 200ms, 100ms);
    pbf_wait(context, 1000ms);
    context.wait_for_all_requests();

    go_home(env.console, context);
    //  (The connection of the controller needs a moment after that search.)
    pbf_press_button(context, BUTTON_ZL, 160ms, 840ms);
    pbf_press_button(context, BUTTON_ZL, 160ms, 840ms);
    pbf_press_button(context, BUTTON_ZL, 160ms, 840ms);
    context.wait_for_all_requests();
    context.wait_for(1000ms);

    home_to_date_time(env.console, context, true);
    roll_date_forward_1(context);
    pbf_press_button(context, BUTTON_HOME, 160ms, ConsoleSettings::instance().SETTINGS_TO_HOME_DELAY0);
    pbf_press_button(context, BUTTON_HOME, 160ms, ConsoleSettings::instance().SETTINGS_TO_HOME_DELAY0);
    pbf_press_button(context, BUTTON_B, 200ms, 1800ms);
    pbf_mash_button(context, BUTTON_B, 5000ms);
    context.wait_for_all_requests();
    if (!partner.back_to_field()){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT,
            "After a skipped day the game does not look as it did before.",
            env.console
        );
    }
}

}


void HiddenItemRNG::pick_up_item(SingleSwitchProgramEnvironment& env, JoyconContext& context){
    using Kind = SleepTextSorter::Kind;
    using Action = HiddenItemHunt::Action;
    HiddenItemRNG_Descriptor::Stats& stats = env.current_stats<HiddenItemRNG_Descriptor::Stats>();

    Xoroshiro128PlusState known(0, 0);
    if (!state_from_text(NUMBERS, known)){
        throw UserSetupError(
            env.console,
            "The numbers of the game are not known yet. Run the step \"Find the numbers\" first, at home."
        );
    }
    HiddenItemOptions options;
    options.lead = LEAD;
    options.skip_days = SKIP_DAYS;
    HiddenItemHunt hunt(options, known, RANGE);

    const auto look_again = [&](const std::string& why, bool wider){
        env.log(why, COLOR_RED);
        if (!hunt.look_again(wider)){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "The texts do not fit the numbers of the game. If the game was closed since, run the step "
                "\"Find the numbers\" again.",
                env.console
            );
        }
    };

    //  (The way that worked at home, but it has to show again that it does.)
    m_cursor.works = false;
    m_cursor.same_texts.clear();
    PartnerMenu partner(env, context, LANGUAGE, m_cursor);
    partner.to_field();

    bool sure = false;
    uint32_t skipped = 0;
    size_t misses = 0;
    for (Action action = hunt.next(); action != Action::PICK_UP; action = hunt.next()){
        switch (action){
        case Action::READ:{
            const Kind kind = partner.read_text();
            if (kind != Kind::FIRST && kind != Kind::SECOND){
                stats.errors++;
                env.update_stats();
                if (++misses == MAX_MISSES){
                    OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::NO_ERROR_REPORT, NO_TEXT, env.console);
                }
                if (hunt.texts() != 0){
                    look_again("A text was not read. Looking for the place again.", false);
                }
                break;
            }
            misses = 0;
            const int first = first_is_peaceful(partner.sorter());
            if (first < 0){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::NO_ERROR_REPORT,
                    "It is not known which text is which. Run the step \"Find the numbers\" again, at home.",
                    env.console
                );
            }
            stats.texts++;
            env.update_stats();
            hunt.read((kind == Kind::FIRST) == (first == 1));
            if (!hunt.sure()){
                sure = false;
                break;
            }
            if (!sure){
                sure = true;
                env.log("The place is known, " + std::to_string(hunt.used()) + " numbers further.", COLOR_BLUE);
                NUMBERS.set(state_to_text(hunt.state()));
                if (skipped != 0 && hunt.used() < 2 * hunt.texts() + 60 * (uint64_t)skipped){
                    env.log("The skipped days did not count for the game. Only reading texts from here on.", COLOR_RED);
                    hunt.stop_skipping();
                }
                skipped = 0;
                const WalkPlan plan = hunt.plan();
                if (plan.found){
                    env.log(
                        "Master Ball after " + std::to_string(plan.texts) + " more texts (" +
                        std::to_string(plan.advances) + " numbers).",
                        COLOR_BLUE
                    );
                }
                send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);
            }
            break;
        }
        case Action::SKIP_DAYS:{
            const uint32_t days = hunt.days();
            env.log("Skipping " + std::to_string(days) + " day(s).");
            for (uint32_t c = 0; c < days; c++){
                skip_day(env, context, partner);
                stats.days++;
                env.update_stats();
            }
            hunt.skipped_days(days);
            skipped = days;
            sure = false;
            break;
        }
        case Action::LOST:
            sure = false;
            look_again("These texts do not come within " + std::to_string(hunt.range()) + " numbers. Looking further.", true);
            break;
        case Action::PICK_UP:
            break;
        }
    }

    env.log("Now the item is a Master Ball. Picking it up.", COLOR_BLUE);
    const Xoroshiro128Plus now(hunt.state());
    const std::string says = partner.pick_up();
    const VideoSnapshot screen = env.console.video().snapshot();
    stats.items++;
    env.update_stats();
    if (says.empty()){
        env.log("The game said nothing that could be read. Look yourself whether the item was picked up.", COLOR_RED);
    }else{
        env.log("The game: \"" + says + "\"", COLOR_BLUE);
    }
    for (uint64_t lead = 0; lead <= 8; lead++){
        env.log("With " + std::to_string(lead) + " numbers until the item: " + item_after(now, lead));
    }
    //  From here the next item can be looked for. (Not further: how many
    //  numbers the game used for this one is what LEAD only assumes.)
    NUMBERS.set(state_to_text(hunt.state()));
    send_program_notification(
        env, NOTIFICATION_ITEM,
        COLOR_YELLOW,
        says.empty() ? "A was pressed for the item, but that it was picked up is not confirmed" : "The item is picked up",
        {{"The game says:", says.empty() ? "(not read)" : says}},
        "",
        screen, true
    );
}


void HiddenItemRNG::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    JoyconContext context(scope, env.console.controller<RightJoycon>());
    assert_16_9_720p_min(env.logger(), env.console);

    if (STEP == Step::FIND_NUMBERS){
        find_numbers(env, context);
    }else{
        pick_up_item(env, context);
        if (FIX_TIME_WHEN_DONE){
            pbf_mash_button(context, BUTTON_B, 3000ms);
            go_home(env.console, context);
            home_to_date_time(env.console, context, false);
            pbf_press_button(context, BUTTON_A, 50ms, 500ms);
            pbf_press_button(context, BUTTON_A, 50ms, 500ms);
            pbf_wait(context, 100ms);
            context.wait_for_all_requests();
            pbf_press_button(context, BUTTON_HOME, 160ms, ConsoleSettings::instance().SETTINGS_TO_HOME_DELAY0);
            resume_game_from_home(env.console, context);
        }
    }

    if (GO_HOME_WHEN_DONE){
        pbf_press_button(context, BUTTON_HOME, 200ms, 1000ms);
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}


}
}
}
