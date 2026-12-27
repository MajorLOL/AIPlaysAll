/*  AIPlaysAll Pokemon XD: the generator, by counting
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <optional>
#include <set>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Images/ImageFilter.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll_PokemonXdRng.h"
#include "AIPlaysAll_PokemonXdSeed.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;
using namespace Pokemon;
using namespace std::chrono_literals;


namespace{

//  The game runs at 30 pictures a second: shorter presses can get lost.
constexpr Milliseconds PRESS(120);

//  Finding the state takes two to five pairs of teams. After this many, what is
//  read makes no sense.
constexpr int MOST_ROLLS_TO_FIND = 25;

//  No way there may take longer than this, in seconds.
constexpr double LONGEST_WAY = 12 * 3600;

//  From the main menu to the state that is the new game, on the European version:
//  the name screen (2), 1000 numbers that the game throws away, and one more. Not
//  measured yet.
constexpr uint16_t NEW_GAME_STEPS = 1003;
//  From the main menu to the first number of a battle, on the American version:
//  loading the save (22, and 24 on the European one) and the begin of the battle
//  (4). Differs per place.
constexpr uint16_t BATTLE_STEPS = 26;

//  When a Shadow Pokemon has others of the same trainer before it, many numbers of
//  steps give the same one: the game makes PIDs until one has the right nature, and
//  ends at the same PID from different places. How many steps the game takes is not
//  certain, so a state is taken for which that is so for this many of the numbers
//  around the setting, up to this far away. It may cost this many seconds more.
constexpr uint32_t STEPS_AROUND = 8;
constexpr int SAFER_FROM = 7;
constexpr double MOST_FOR_SAFER = 30 * 60;

//  An attempt that was this many steps off corrects the setting. Further away it
//  is something else: a change of Rumble too few, or a press too many.
constexpr int64_t MOST_CORRECTION = 100;


const std::string& game_name(){
    static const std::string NAME = STRING_POKEMON + " XD";
    return NAME;
}

//  With capitals, as the tools for this write it.
std::string hex(uint32_t state){
    std::string ret = tostr_hex_padded(8, state);
    for (char& ch : ret){
        ch = ch >= 'a' && ch <= 'z' ? (char)(ch - 'a' + 'A') : ch;
    }
    return ret;
}
std::string duration(double seconds){
    const int minutes = (int)std::llround(seconds / 60);
    if (minutes < 1){
        return "less than a minute";
    }
    if (minutes < 60){
        return "about " + std::to_string(minutes) + (minutes == 1 ? " minute" : " minutes");
    }
    return "about " + std::to_string(minutes / 60) + (minutes < 120 ? " hour " : " hours ") + std::to_string(minutes % 60)
        + " minutes";
}
std::string times(uint32_t count){
    return count == 1 ? "once" : std::to_string(count) + " times";
}

EnumDropdownOption<OrreConsole> console_option(){
    return EnumDropdownOption<OrreConsole>(
        "<b>What the game runs on:</b>",
        {
            {OrreConsole::GAMECUBE_APP, "gamecube-app", "Switch 2, the GameCube app of Nintendo Switch Online"},
            {OrreConsole::GAMECUBE,     "gamecube",     "GameCube, with a BlueRetro adapter"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        OrreConsole::GAMECUBE_APP
    );
}

const IntegerEnumDropdownDatabase& nature_database(){
    static const IntegerEnumDropdownDatabase database = [](){
        IntegerEnumDropdownDatabase ret;
        ret.add(0, "any", "Any");
        for (size_t c = 0; c < xd_nature_names().size(); c++){
            std::string slug = xd_nature_names()[c];
            slug[0] = (char)(slug[0] - 'A' + 'a');
            ret.add(c + 1, slug, xd_nature_names()[c]);
        }
        return ret;
    }();
    return database;
}

//  The Shadow Pokemon, and after them what is given to the player.
const IntegerEnumDropdownDatabase& target_database(){
    static const IntegerEnumDropdownDatabase database = [](){
        IntegerEnumDropdownDatabase ret;
        auto slug = [](const std::string& name){
            std::string letters;
            for (char ch : name){
                if (ch >= 'A' && ch <= 'Z'){
                    letters += (char)(ch - 'A' + 'a');
                }else if (ch >= 'a' && ch <= 'z'){
                    letters += ch;
                }else if (ch == ' '){
                    letters += '-';
                }
            }
            return letters;
        };
        size_t value = 0;
        for (const XdShadow& shadow : xd_shadows()){
            ret.add(
                value++, slug(shadow.name),
                "Shadow " + std::string(shadow.name) + ", Lv. " + std::to_string(shadow.level)
            );
        }
        for (const XdGift& gift : xd_gifts()){
            ret.add(
                value++, slug(gift.name),
                std::string(gift.name) + ", Lv. " + std::to_string(gift.level) + (gift.own_id ? " (Mt. Battle)" : " (trade)")
            );
        }
        return ret;
    }();
    return database;
}


//  Steps of the generator, in one calculation.
class XdJump{
public:
    explicit XdJump(uint32_t steps)
        : m_add(xd_rng_advance(0, steps))
        , m_multiply(xd_rng_advance(1, steps) - m_add)
    {}
    uint32_t operator()(uint32_t state) const{ return state * m_multiply + m_add; }

private:
    uint32_t m_add;
    uint32_t m_multiply;
};


//  Looks at the teams of the quick battles, and asks for new ones.
class QuickBattles{
public:
    QuickBattles(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context, OrreConsole console,
        std::atomic<uint64_t>& rolls, uint32_t tsv = XD_NO_TSV
    )
        : m_env(env)
        , m_context(context)
        , m_console(console)
        , m_view(OrreGame::XD, console)
        , m_rolls(rolls)
        , m_tracker(tsv)
    {
        if (!snapshot()){
            throw UserSetupError(env.logger(), "There is no picture of the console: check the capture card.");
        }
        //  The first text takes the longest: the model is loaded.
        OCR::ensure_ocr_instances(Language::English, 1);
        read(m_view.game());
    }

    const XdQuickTracker& tracker() const{ return m_tracker; }
    const VideoSnapshot& screen() const{ return m_screen; }
    //  How long a new pair of teams takes, in seconds.
    double seconds_per_roll() const{ return m_timed == 0 ? 6 : m_seconds / m_timed; }

    //  All that is on the screen now.
    std::string text(){
        snapshot();
        return read(m_view.game());
    }

    //  The program begins on the screen with the teams.
    void begin(){
        XdQuickSeen seen;
        for (int c = 0; c < 4; c++){
            seen = look(true);
            if (seen.complete()){
                add(seen);
                return;
            }
            m_context.wait_for(1000ms);
        }
        throw UserSetupError(
            m_env.logger(),
            "The two teams of a quick battle were not recognised (read: " + seen.to_str() + "). In the main menu choose VS Mode, "
            "Quick Battle, the battle against the computer and Ultimate, in English, and start the program when the two "
            "teams are on the screen."
        );
    }

    //  Until it is known where the generator is, and one more pair of teams came
    //  as expected. The state after the teams on the screen.
    uint32_t find(){
        int rolls = 0;
        while (!m_tracker.state() || m_tracker.confirmed() == 0){
            if (++rolls > MOST_ROLLS_TO_FIND){
                fail(
                    "After " + std::to_string(MOST_ROLLS_TO_FIND) + " pairs of teams it is still not known where the "
                    "generator is. The numbers on the screen are read wrong, or something else moves the generator. The "
                    "last one: " + m_last.to_str() + "."
                );
            }
            roll();
        }
        return *m_tracker.state();
    }

    //  Back to the list of difficulties, and to new teams. True: they were known
    //  before.
    bool roll(){
        const WallClock start = current_time();
        const std::string list = back_to_the_list();
        for (int tries = 0; tries < 3; tries++){
            press(true, 800ms);
            const WallClock limit = current_time() + 5s;
            do{
                const XdQuickSeen seen = look(false);
                if (shows_teams(seen)){
                    m_rolls++;
                    m_env.update_stats();
                    const bool ret = add(look_until_clear(seen)) == XdQuickTracker::Outcome::FITS;
                    if (ret){
                        m_seconds += std::chrono::duration<double>(current_time() - start).count();
                        m_timed++;
                    }
                    return ret;
                }
                m_context.wait_for(200ms);
            }while (current_time() < limit);
            //  Once more only when the same list is still there: A on another
            //  screen could begin a battle.
            if (!same_list(list, text())){
                break;
            }
            m_env.log("The list of difficulties is still there: A once more.");
        }
        fail(
            "A on the list of difficulties did not lead to two teams. Choose Ultimate once by hand, and start the program "
            "again when the teams are on the screen."
        );
    }

    //  The player goes through the menus until teams are shown, after which the
    //  first teams come from this state. True: they do.
    bool wait_for_teams_from(uint32_t state){
        const XdQuickBattle expected = xd_quick_battle(state, m_tracker.tsv());
        const std::optional<XdQuickBattle> old = m_tracker.shown();
        const WallClock limit = current_time() + 60min;
        bool gone = false;
        while (current_time() < limit){
            const XdQuickSeen seen = look(false);
            if (seen.complete() && xd_quick_misses(expected, seen) <= 1){
                m_tracker.moved_to(state);
                return add(seen) == XdQuickTracker::Outcome::FITS;
            }
            //  The teams from before can be read again after a picture in which
            //  they were not: the player is still there then.
            if (old && seen.complete() && xd_quick_misses(*old, seen) <= 1){
                gone = false;
            }else if (!shows_teams(seen)){
                gone = true;
            }else if (gone && seen.complete()){
                m_tracker.moved_to(state);
                return add(look_until_clear(seen)) == XdQuickTracker::Outcome::FITS;
            }
            m_context.wait_for(700ms);
        }
        fail("The teams of a quick battle did not come back within an hour.");
    }

    [[noreturn]] void fail(const std::string& message){
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::NO_ERROR_REPORT, message, m_env.console);
    }

    //  For the calculations: they stop when the program does.
    OrreSearchProgress progress(){
        return [this](double){
            m_context.throw_if_cancelled();
            return true;
        };
    }

private:
    bool snapshot(){
        VideoSnapshot now = m_env.console.video().snapshot();
        if (!now){
            return false;
        }
        m_screen = std::move(now);
        m_view.look_for_borders(*m_screen.frame);
        return true;
    }
    std::string read(const ImageFloatBox& box, OCR::PageSegMode mode = OCR::PageSegMode::AUTO) const{
        return OCR::ocr_read(Language::English, extract_box_reference(*m_screen.frame, box), mode);
    }
    void press(bool a, Milliseconds wait){
        //  A BlueRetro adapter goes by the places of the buttons.
        const Button button = m_console == OrreConsole::GAMECUBE_APP
            ? (a ? BUTTON_A : BUTTON_B)
            : (a ? BUTTON_B : BUTTON_Y);
        pbf_press_button(m_context, button, PRESS, wait);
        m_context.wait_for_all_requests();
    }

    //  Also when only a part of them was read.
    static bool shows_teams(const XdQuickSeen& seen){
        return seen.player >= 0 || seen.enemy >= 0 || seen.numbers.size() >= 2;
    }

    //  Where the names and the numbers are on this screen is only known from
    //  descriptions, so all of the picture is read, and its halves by themselves
    //  when that is not enough, or always with "everything".
    XdQuickSeen look(bool everything){
        snapshot();
        std::vector<std::string> texts{read(m_view.game())};
        XdQuickSeen seen = xd_read_quick_battle(texts);
        if (!everything && (seen.complete() || !shows_teams(seen))){
            return seen;
        }
        const ImageFloatBox HALVES[] = {
            m_view.box(0.0, 0.0, 0.5, 1.0),
            m_view.box(0.5, 0.0, 0.5, 1.0),
            m_view.box(0.0, 0.0, 1.0, 0.5),
            m_view.box(0.0, 0.5, 1.0, 0.5),
        };
        for (const ImageFloatBox& box : HALVES){
            texts.emplace_back(read(box, OCR::PageSegMode::SINGLE_BLOCK));
        }
        seen = xd_read_quick_battle(texts);
        if (!seen.complete()){
            //  Only what is nearly white, as black on white.
            const ImageRGB32 letters = to_blackwhite_rgb32_range(
                extract_box_reference(*m_screen.frame, m_view.game()), true, 0xffb0b0b0, 0xffffffff
            );
            texts.emplace_back(OCR::ocr_read(Language::English, letters, OCR::PageSegMode::AUTO));
            texts.emplace_back(OCR::ocr_read(Language::English, letters, OCR::PageSegMode::SINGLE_BLOCK));
            seen = xd_read_quick_battle(texts);
        }
        return seen;
    }

    //  The teams can still be coming in, and a number can be read wrong.
    XdQuickSeen look_until_clear(XdQuickSeen seen){
        std::optional<XdQuickBattle> expected;
        if (m_tracker.state()){
            expected = xd_quick_battle(*m_tracker.state(), m_tracker.tsv());
        }
        for (int c = 0; c < 4; c++){
            if (expected ? xd_quick_misses(*expected, seen) <= (c < 2 ? 0 : 1) : c != 0 && seen.complete()){
                break;
            }
            m_context.wait_for(400ms);
            seen = look(true);
        }
        return seen;
    }

    XdQuickTracker::Outcome add(const XdQuickSeen& seen){
        using Outcome = XdQuickTracker::Outcome;
        m_last = seen;
        const std::string text = seen.to_str();
        const Outcome outcome = m_tracker.add(seen, progress());
        switch (outcome){
        case Outcome::MORE:
            m_env.log(
                text + (m_tracker.left() > 1 ? ". This many states fit: " + std::to_string(m_tracker.left()) + "." : "")
            );
            break;
        case Outcome::FOUND:
            m_env.log(text + ". The generator is at " + hex(*m_tracker.state()) + ".", COLOR_BLUE);
            break;
        case Outcome::FITS:
            m_env.log(text + ", as expected. Now at " + hex(*m_tracker.state()) + ".");
            break;
        case Outcome::SAME:
            m_env.log(text + ": still the same teams.", COLOR_ORANGE);
            break;
        case Outcome::SKIPPED:
            m_env.log(
                text + ". Not what was expected, but it follows from the same state. Now at " + hex(*m_tracker.state()) + ".",
                COLOR_ORANGE
            );
            break;
        case Outcome::LOST:
            m_env.log(text + ". That was not expected: the calculation begins again.", COLOR_ORANGE);
            break;
        }
        return outcome;
    }

    //  Its text.
    std::string back_to_the_list(){
        for (int tries = 0; tries < 4; tries++){
            press(false, 700ms);
            const WallClock limit = current_time() + 2500ms;
            std::string last;
            do{
                const std::string now = text();
                if (shows_teams(xd_read_quick_battle({now}))){
                    last.clear();
                }else if (same_words(last, now)){
                    return now;
                }else{
                    last = now;
                }
                m_context.wait_for(150ms);
            }while (current_time() < limit);
            if (!last.empty()){
                return last;
            }
        }
        fail("The two teams stay on the screen after B.");
    }

    //  At least half of the words of the first text are in the second one.
    static bool same_words(const std::string& before, const std::string& now){
        const std::set<std::string> first = words(before);
        const std::set<std::string> second = words(now);
        size_t same = 0;
        for (const std::string& word : first){
            same += second.count(word);
        }
        return same != 0 && same * 2 >= first.size();
    }
    //  Certain enough for another A: nearly all words of both are the same. The
    //  screen with the teams can have half of them too, in its headings.
    static bool same_list(const std::string& before, const std::string& now){
        const std::set<std::string> first = words(before);
        const std::set<std::string> second = words(now);
        size_t same = 0;
        for (const std::string& word : first){
            same += second.count(word);
        }
        return same != 0 && same * 4 >= std::max(first.size(), second.size()) * 3;
    }
    static std::set<std::string> words(const std::string& text){
        std::set<std::string> ret;
        std::string word;
        for (char ch : text + " "){
            if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z')){
                word += (char)(ch | 0x20);
                continue;
            }
            if (word.size() >= 3){
                ret.insert(word);
            }
            word.clear();
        }
        return ret;
    }

private:
    SingleSwitchProgramEnvironment& m_env;
    ProControllerContext& m_context;
    OrreConsole m_console;
    OrreView m_view;
    VideoSnapshot m_screen;
    std::atomic<uint64_t>& m_rolls;
    XdQuickTracker m_tracker;
    XdQuickSeen m_last;
    double m_seconds = 0;
    int m_timed = 0;
};


//  What the player does, in words, from the step "from" up to "to".
std::vector<std::string> steps_of_the_player(const XdMenuPlan& plan, size_t from, size_t to){
    std::vector<std::string> ret;
    for (size_t c = from; c < to; c++){
        const XdMenuStep& step = plan.steps[c];
        switch (step.action){
        case XdMenuAction::ROLL:
            break;
        case XdMenuAction::LEAVE:
            ret.emplace_back("Press B until you are in the main menu.");
            break;
        case XdMenuAction::RUMBLE_SAVE:
            ret.emplace_back(
                "Change Rumble in the options of the main menu and save the options, " + times(step.times)
                + (step.times == 1 ? "." : ": each time change it, save it, and go in again.")
            );
            break;
        case XdMenuAction::NAME_SCREEN:
            ret.emplace_back(
                "Choose New Game, go on to the screen where you type your name, and go back to the main menu with B, "
                + times(step.times) + "."
            );
            break;
        case XdMenuAction::ENTER:
            ret.emplace_back(
                c + 1 < plan.steps.size() && plan.steps[c + 1].action == XdMenuAction::LEAVE
                ? "Open VS Mode and Quick Battle, up to the list of difficulties, and go no further."
                : "Open VS Mode, Quick Battle, the battle against the computer and Ultimate, until two teams are on the "
                    "screen. The program goes on by itself then."
            );
            break;
        }
    }
    return ret;
}
std::string numbered(const std::vector<std::string>& lines){
    std::string ret;
    for (size_t c = 0; c < lines.size(); c++){
        ret += (c == 0 ? "" : "\n") + std::to_string(c + 1) + ". " + lines[c];
    }
    return ret;
}

//  Shows the player what to do now: in the panel, in the log and as a message.
void tell_player(
    SingleSwitchProgramEnvironment& env, const QuickBattles& battles,
    TextEditOption& option, EventNotificationOption& notification,
    const std::vector<std::string>& lines, const std::string& expected = ""
){
    const std::string text = numbered(lines) + (expected.empty() ? "" : "\n" + expected);
    option.set(text);
    env.log("Now it is your turn:", COLOR_PURPLE);
    for (size_t c = 0; c < lines.size(); c++){
        env.log(std::to_string(c + 1) + ". " + lines[c], COLOR_PURPLE);
    }
    if (!expected.empty()){
        env.log(expected, COLOR_PURPLE);
    }
    send_program_notification(
        env, notification, COLOR_BLUE,
        "Your turn", {{"What to do now:", text}}, "", *battles.screen().frame
    );
}

//  Where the generator is after a step of the player.
uint32_t after_step(uint32_t state, const XdMenuStep& step, uint32_t tsv){
    switch (step.action){
    case XdMenuAction::ROLL:
    case XdMenuAction::LEAVE:
        break;
    case XdMenuAction::ENTER:
        for (uint32_t c = 0; c < step.times; c++){
            state = xd_enter_quick_battle(state, tsv);
        }
        break;
    case XdMenuAction::RUMBLE_SAVE:
        return xd_rng_advance(state, XD_RUMBLE_SAVE_STEPS * step.times);
    case XdMenuAction::NAME_SCREEN:
        return xd_rng_advance(state, XD_NAME_SCREEN_STEPS * step.times);
    }
    return state;
}

struct XdArrival{
    //  In the main menu, when the player has done all steps.
    uint32_t menu = 0;
    std::vector<std::string> steps;
};
//  Takes new teams until only the player's part of the way is left. "safer": those of
//  the wanted states with the best chance. One of them is taken when it does not
//  cost much more.
XdArrival count_to(
    SingleSwitchProgramEnvironment& env, QuickBattles& battles,
    TextEditOption& option, EventNotificationOption& your_turn, EventNotificationOption& status,
    const std::function<bool(uint32_t)>& wanted, const std::function<bool(uint32_t)>& safer,
    bool name_screens
){
    while (true){
        const uint32_t state = battles.find();
        XdMenuCosts costs;
        costs.roll = battles.seconds_per_roll();
        costs.name_screens = name_screens;
        std::optional<XdMenuPlan> plan = xd_plan_menus(
            state, wanted, costs, LONGEST_WAY, battles.tracker().tsv(), battles.progress()
        );
        if (plan && safer){
            const std::optional<XdMenuPlan> other = xd_plan_menus(
                state, safer, costs, plan->cost + MOST_FOR_SAFER, battles.tracker().tsv(), battles.progress()
            );
            plan = other ? other : plan;
        }
        if (!plan){
            throw UserSetupError(
                env.logger(),
                "What you want does not come within twelve hours from here. Ask for less: more Trainer IDs, no nature, or "
                "lower IVs. Or start the game again and try from another place."
            );
        }

        uint32_t left = plan->count(XdMenuAction::ROLL);
        env.log(
            "The way there, " + std::to_string(plan->distance) + " steps. New teams: " + std::to_string(left) + " ("
                + duration(left * costs.roll) + "). Out of Quick Battle and in again: "
                + std::to_string(plan->count(XdMenuAction::ENTER)) + ". Changes of Rumble: "
                + std::to_string(plan->count(XdMenuAction::RUMBLE_SAVE)) + ". Visits to the name screen: "
                + std::to_string(plan->count(XdMenuAction::NAME_SCREEN)) + ".",
            COLOR_PURPLE
        );

        bool as_expected = true;
        bool first_is_there = false;
        uint32_t now = state;
        for (size_t c = 0; c < plan->steps.size() && as_expected;){
            if (plan->steps[c].action == XdMenuAction::ROLL){
                for (uint32_t roll = first_is_there ? 1 : 0; roll < plan->steps[c].times && as_expected; roll++){
                    as_expected = battles.roll();
                    left--;
                    if (left % 25 == 0 && left != 0){
                        env.log("Teams still to go: " + std::to_string(left) + ".");
                    }
                    send_program_status_notification(env, status);
                }
                now = battles.tracker().state().value_or(0);
                first_is_there = false;
                c++;
                continue;
            }

            //  The player's part, up to where the program can go on.
            size_t end = c;
            while (end < plan->steps.size() && plan->steps[end].action != XdMenuAction::ROLL){
                now = after_step(now, plan->steps[end], battles.tracker().tsv());
                end++;
            }
            const std::vector<std::string> steps = steps_of_the_player(*plan, c, end);
            if (end == plan->steps.size()){
                return {now, steps};
            }
            tell_player(env, battles, option, your_turn, steps);
            as_expected = battles.wait_for_teams_from(now);
            option.set("Nothing: the program goes on by itself.");
            left--;
            first_is_there = true;
            c = end;
        }
        env.log("Not everything came as expected: a new way is calculated.", COLOR_ORANGE);
    }
}


//  All of them: what the option says, or an error.
XdWanted read_wishes(Logger& logger, size_t nature, const std::string& ivs){
    XdWanted ret;
    ret.nature = (int)nature - 1;
    const std::optional<XdStats> least = xd_parse_ivs(ivs);
    if (!least){
        throw UserSetupError(
            logger,
            "The lowest IVs are six numbers from 0 to 31: HP, Attack, Defense, Sp. Atk, Sp. Def and Speed. For example "
            "20/0/20/25/20/31."
        );
    }
    ret.least_ivs = *least;
    return ret;
}

std::string about(const XdEevee& game){
    XdPokemon eevee;
    eevee.ivs = game.ivs;
    eevee.nature = game.nature;
    eevee.male = game.male;
    return "Trainer ID " + tostr_padded(5, game.trainer_id) + ", Secret ID " + tostr_padded(5, game.secret_id) + ", Eevee: "
        + eevee.to_str() + (game.shiny ? ", shiny" : "");
}

}   //  namespace


//
//  Seed Finder
//

PokemonXdSeedFinder_Descriptor::PokemonXdSeedFinder_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonXD:SeedFinder",
        game_name(), "Seed Finder",
        "",
        "Find out where the random number generator of the game is, from the teams of a few quick battles.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct PokemonXdSeedFinder_Descriptor::Stats : public StatsTracker{
    Stats()
        : rolls(m_stats["Teams"])
        , found(m_stats["Found"])
    {
        m_display_order.emplace_back("Teams");
        m_display_order.emplace_back("Found");
    }

    std::atomic<uint64_t>& rolls;
    std::atomic<uint64_t>& found;
};
std::unique_ptr<StatsTracker> PokemonXdSeedFinder_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> PokemonXdSeedFinder_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<PokemonXdSeedFinder>();
}


PokemonXdSeedFinder::PokemonXdSeedFinder()
    : HOW_TO(
        "<b>Before you start:</b> the game must be in English. In the main menu choose VS Mode, Quick Battle, the battle "
        "against the computer and Ultimate. When the two teams are on the screen, with their HP, start this program. Do "
        "not begin the battle.<br><br>"
        "The program goes back with B and opens new teams with A, three to six times. The teams and their HP tell "
        "exactly where the random number generator of the game is. In these menus it stands still, so the number stays "
        "right until you do something else. It works with the European and the American version.<br><br>"
        "Experimental: the calculation was checked against other tools, the program was not tried on a console yet. "
        "Watch it the first time."
    )
    , CONSOLE(console_option())
    , FOUND(
        "<b>Found:</b><br>The state of the generator while the last teams are on the screen, and what comes next.",
        LockMode::READ_ONLY,
        "-", ""
    )
    , NOTIFICATION_FOUND("Found", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
    , NOTIFICATIONS({
        &NOTIFICATION_FOUND,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(CONSOLE);
    PA_ADD_STATIC(FOUND);
    PA_ADD_OPTION(NOTIFICATIONS);
}

void PokemonXdSeedFinder::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    PokemonXdSeedFinder_Descriptor::Stats& stats = env.current_stats<PokemonXdSeedFinder_Descriptor::Stats>();

    ProControllerContext context(scope, env.console.controller<ProController>());
    if (!context->is_ready()){
        throw UserSetupError(env.logger(), "Controller is not ready.");
    }
    FOUND.set("-");
    QuickBattles battles(env, context, CONSOLE, stats.rolls);
    battles.begin();
    const uint32_t state = battles.find();

    std::string found = hex(state);
    XdQuickBattle next = xd_quick_battle(state, battles.tracker().tsv());
    for (int c = 0; c < 3; c++){
        found += "\n" + std::string(c == 0 ? "Next teams: " : "After that: ") + next.to_str();
        next = xd_quick_battle(next.after, battles.tracker().tsv());
    }
    FOUND.set(found);
    stats.found++;
    env.update_stats();
    env.log("The generator is at " + found, COLOR_GREEN);
    send_program_notification(
        env, NOTIFICATION_FOUND, COLOR_GREEN,
        "Found", {{"State of the generator:", found}}, "", *battles.screen().frame
    );
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}



//
//  Trainer ID (EU)
//

PokemonXdTrainerId_Descriptor::PokemonXdTrainerId_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonXD:TrainerId",
        game_name(), "Trainer ID (EU)",
        "",
        "European version: begin a new game with a Trainer ID that you choose, with a shiny Eevee, or with an Eevee of the "
        "nature and IVs that you want. By counting, without any timing.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct PokemonXdTrainerId_Descriptor::Stats : public StatsTracker{
    Stats()
        : rolls(m_stats["Teams"])
        , attempts(m_stats["Attempts"])
    {
        m_display_order.emplace_back("Teams");
        m_display_order.emplace_back("Attempts");
    }

    std::atomic<uint64_t>& rolls;
    std::atomic<uint64_t>& attempts;
};
std::unique_ptr<StatsTracker> PokemonXdTrainerId_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> PokemonXdTrainerId_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<PokemonXdTrainerId>();
}


PokemonXdTrainerId::PokemonXdTrainerId()
    : HOW_TO(
        "<b>For the European version of the game</b>, in English. In the American one the generator runs on while you "
        "type your name: use Trainer ID or Shiny Eevee there.<br><br>"
        "<b>Before you start:</b> in the main menu choose VS Mode, Quick Battle, the battle against the computer and "
        "Ultimate. When the two teams are on the screen, with their HP, start this program. Do not begin the "
        "battle.<br><br>"
        "The program opens new teams until it knows where the random number generator of the game is, and goes on until "
        "that is close to what you want. The last steps are yours: What to do now says exactly what to press. There is "
        "no timing in it, but do nothing else in between. The program never saves. <b>When you save the new game, it "
        "replaces the one that you have.</b><br><br>"
        "One Trainer ID takes about a quarter of an hour, a shiny Eevee with any ID about eight minutes, and with a nature "
        "half an hour. "
        "One certain ID and a shiny Eevee together exist in only about 8 of the 4 billion states of the generator, too few "
        "to reach: allow many IDs then, such as 10000-19999.<br><br>"
        "<b>The first attempt will probably give another ID</b>, because nobody has measured yet how many steps the game "
        "takes by itself. Tell the program which ID came, and it corrects that.<br><br>"
        "Experimental: the calculation was checked against other tools, the program was not tried on a console yet."
    )
    , CONSOLE(console_option())
    , TRAINER_IDS(
        false,
        "<b>Trainer IDs:</b><br>One or more, with a comma between them, or a range. Leave it empty for any ID.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "12345, 777, 10000-10099"
    )
    , SHINY(
        "<b>Shiny Eevee</b>",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , NATURE(
        "<b>Nature of the Eevee:</b>",
        nature_database(),
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , LEAST_IVS(
        false,
        "<b>Lowest IVs:</b><br>HP, Attack, Defense, Sp. Atk, Sp. Def and Speed. Leave it empty for any.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "20/0/20/25/20/31"
    )
    , CAME(
        false,
        "<b>Trainer ID that came:</b><br>After an attempt that gave another ID, fill in here which one it was before "
        "you start again. Or start the program once on the summary of your Eevee, on the page with the ID.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        ""
    )
    , STEPS(
        "<b>Steps of the game itself:</b><br>How far the generator goes between the main menu and the Trainer ID. The "
        "program corrects this number with the ID that came.",
        LockMode::LOCK_WHILE_RUNNING,
        NEW_GAME_STEPS, 1, 60000
    )
    , LAST_ATTEMPT(
        false,
        "",
        LockMode::LOCK_WHILE_RUNNING,
        "", ""
    )
    , TO_DO(
        "<b>What to do now:</b>",
        LockMode::READ_ONLY,
        "-", ""
    )
    , NOTIFICATION_YOUR_TURN("Your Turn", true, true, ImageAttachmentMode::JPG, {"Notifs"})
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_YOUR_TURN,
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    LAST_ATTEMPT.set_visibility(ConfigOptionState::HIDDEN);

    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(CONSOLE);
    PA_ADD_OPTION(TRAINER_IDS);
    PA_ADD_OPTION(SHINY);
    PA_ADD_OPTION(NATURE);
    PA_ADD_OPTION(LEAST_IVS);
    PA_ADD_OPTION(CAME);
    PA_ADD_OPTION(STEPS);
    PA_ADD_OPTION(LAST_ATTEMPT);
    PA_ADD_STATIC(TO_DO);
    PA_ADD_OPTION(NOTIFICATIONS);
}

void PokemonXdTrainerId::learn(SingleSwitchProgramEnvironment& env, uint16_t trainer_id, int nature){
    const std::string last = LAST_ATTEMPT;
    if (last.empty()){
        env.log(
            "There was no attempt before this one, so Trainer ID " + std::to_string(trainer_id) + " tells nothing.",
            COLOR_ORANGE
        );
        return;
    }
    const uint32_t menu = (uint32_t)std::strtoul(last.c_str(), nullptr, 16);
    const uint32_t steps = STEPS;
    //  Further away the same ID also comes by chance: one in 65536 steps has it,
    //  and one in 25 of those the nature.
    const uint32_t most = nature >= 0 ? 20000 : 2000;
    const std::optional<int64_t> off = xd_steps_off(menu, steps, trainer_id, nature, most);
    const std::string came = "Trainer ID " + std::to_string(trainer_id);
    if (!off){
        env.log(
            came + " does not come within " + std::to_string(most) + " steps of the last attempt: something else moved the "
            "generator, or the ID is not right. The number of steps stays as it is.",
            COLOR_RED
        );
        //  The attempt stays: the right ID can still be filled in.
        return;
    }else if (*off == 0){
        env.log(came + " is exactly what the last attempt should give.", COLOR_GREEN);
    }else{
        const int64_t far_off = std::abs(*off);
        const std::string text = came + " comes " + std::to_string(far_off) + (far_off == 1 ? " step " : " steps ")
            + (*off < 0 ? "earlier" : "later") + " than expected.";
        if (far_off % XD_RUMBLE_SAVE_STEPS == 0){
            env.log(
                text + " One change of Rumble is " + std::to_string(XD_RUMBLE_SAVE_STEPS) + " steps, so probably there was "
                "one too " + (*off < 0 ? "few" : "many") + ". The number of steps stays as it is.",
                COLOR_ORANGE
            );
        }else if (far_off > MOST_CORRECTION){
            env.log(
                text + " That is too much for the game itself: something else moved the generator. The number of steps stays "
                "as it is.",
                COLOR_ORANGE
            );
        }else{
            STEPS.set((uint16_t)std::max<int64_t>((int64_t)steps + *off, 1));
            env.log(text + " The number of steps is " + std::to_string(STEPS) + " from now on.", COLOR_GREEN);
        }
    }
    LAST_ATTEMPT.set("");
}

void PokemonXdTrainerId::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    PokemonXdTrainerId_Descriptor::Stats& stats = env.current_stats<PokemonXdTrainerId_Descriptor::Stats>();

    ProControllerContext context(scope, env.console.controller<ProController>());
    if (!context->is_ready()){
        throw UserSetupError(env.logger(), "Controller is not ready.");
    }

    XdWanted wishes = read_wishes(env.logger(), NATURE.current_value(), LEAST_IVS);
    wishes.shiny = SHINY;
    const auto ids = xd_parse_ids(TRAINER_IDS);
    if (!ids){
        throw UserSetupError(
            env.logger(),
            "The Trainer IDs are numbers from 0 to 65535 with a comma between them, or a range such as 10000-10099."
        );
    }
    wishes.trainer_ids = *ids;
    if (ids->empty() && !wishes.shiny && wishes.nature < 0 && wishes.least_ivs == XdStats{}){
        throw UserSetupError(env.logger(), "Choose what you want first: a Trainer ID, a shiny Eevee, a nature or IVs.");
    }
    TO_DO.set("Nothing: the program goes on by itself.");

    const auto came = xd_parse_ids(CAME);
    if (!came || came->size() > 1 || (came->size() == 1 && (*came)[0].first != (*came)[0].second)){
        throw UserSetupError(env.logger(), "The Trainer ID that came is one number from 0 to 65535.");
    }
    if (!came->empty()){
        learn(env, (*came)[0].first, -1);
        CAME.set("");
    }

    QuickBattles battles(env, context, CONSOLE, stats.rolls);
    XdEeveeSeen eevee;
    read_xd_summary(battles.text(), eevee);
    if (eevee.trainer_id >= 0){
        learn(env, (uint16_t)eevee.trainer_id, eevee.nature);
        TO_DO.set("For another attempt, go back to the main menu and to the teams of a quick battle, and start the program again.");
        send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
        return;
    }

    battles.begin();
    const XdJump jump(STEPS);
    XdArrival arrival = count_to(
        env, battles, TO_DO, NOTIFICATION_YOUR_TURN, NOTIFICATION_STATUS_UPDATE,
        [&](uint32_t state){ return wishes.fits(xd_new_game(jump(state))); }, nullptr,
        true
    );
    LAST_ATTEMPT.set(hex(arrival.menu));
    stats.attempts++;
    env.update_stats();

    arrival.steps.emplace_back("Choose New Game, type your name and confirm it.");
    tell_player(
        env, battles, TO_DO, NOTIFICATION_YOUR_TURN, arrival.steps,
        "Expected: " + about(xd_new_game(jump(arrival.menu)))
            + ". When another ID comes, fill it in under Trainer ID that came, and start again."
    );
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}



//
//  Shadow RNG
//

PokemonXdShadowRng_Descriptor::PokemonXdShadowRng_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonXD:ShadowRng",
        game_name(), "Shadow RNG",
        "",
        "Get a Shadow Pokemon, a trade or the prize of Mt. Battle with the nature and IVs that you want. By counting, "
        "without any timing.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct PokemonXdShadowRng_Descriptor::Stats : public StatsTracker{
    Stats()
        : rolls(m_stats["Teams"])
        , attempts(m_stats["Attempts"])
    {
        m_display_order.emplace_back("Teams");
        m_display_order.emplace_back("Attempts");
    }

    std::atomic<uint64_t>& rolls;
    std::atomic<uint64_t>& attempts;
};
std::unique_ptr<StatsTracker> PokemonXdShadowRng_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> PokemonXdShadowRng_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<PokemonXdShadowRng>();
}


PokemonXdShadowRng::PokemonXdShadowRng()
    : HOW_TO(
        "<b>Before you start:</b> the game must be in English. Save right in front of the trainer or the person who "
        "gives the Pokemon, where nobody else walks around. It must be your first battle against that trainer: after it "
        "a Shadow Pokemon does not change any more. Then turn the console off and on (or close the game and start it "
        "again), and do no battle before this one, because the camera of the last battles counts too.<br><br>"
        "In the main menu choose VS Mode, Quick Battle, the battle against the computer and Ultimate. When the two teams "
        "are on the screen, with their HP, start this program. Do not begin the battle.<br><br>"
        "The program opens new teams until it knows where the random number generator of the game is, and goes on until "
        "that is close to what you want. The last steps are yours: What to do now says exactly what to press. There is "
        "no timing in it, but do nothing else in between. The program never saves.<br><br>"
        "<b>The first attempt will probably give another one</b>: how many steps the game takes from the main menu to the "
        "battle differs per place, and is not measured yet. The log then shows what comes with each number of steps. Find "
        "yours in it, by its nature, gender and stats, and fill in that number.<br><br>"
        "A Shadow Pokemon of this game is never shiny.<br><br>"
        "Experimental: the calculation follows PokemonXDRNGLibrary, the program was not tried on a console yet."
    )
    , CONSOLE(console_option())
    , EUROPEAN(
        "<b>European version</b><br>There a visit to the name screen of a new game moves the generator by 2 steps. In the "
        "American one it runs on in that screen, so the program does not use it.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , TARGET(
        "<b>Pokemon:</b>",
        target_database(),
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , NATURE(
        "<b>Nature:</b>",
        nature_database(),
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , LEAST_IVS(
        false,
        "<b>Lowest IVs:</b><br>HP, Attack, Defense, Sp. Atk, Sp. Def and Speed. Leave it empty for any.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "20/0/20/25/20/31"
    )
    , SHINY(
        "<b>Shiny</b><br>Only for the prize of Mt. Battle, which gets your own Trainer ID.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , PLAYER_IDS(
        false,
        "<b>Your Trainer ID and Secret ID:</b><br>Needed for a shiny one. For the others they only prevent a rare "
        "mistake, so leave it empty when you do not know them.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "12345/54321"
    )
    , STEPS(
        "<b>Steps of the game itself:</b><br>How far the generator goes between the main menu and the first moment of the "
        "battle, or the gift. A first guess is 28 for a battle on the European version and 26 on the American one, and 4 "
        "less for a gift.",
        LockMode::LOCK_WHILE_RUNNING,
        BATTLE_STEPS, 0, 60000
    )
    , TO_DO(
        "<b>What to do now:</b>",
        LockMode::READ_ONLY,
        "-", ""
    )
    , NOTIFICATION_YOUR_TURN("Your Turn", true, true, ImageAttachmentMode::JPG, {"Notifs"})
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_YOUR_TURN,
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(CONSOLE);
    PA_ADD_OPTION(EUROPEAN);
    PA_ADD_OPTION(TARGET);
    PA_ADD_OPTION(NATURE);
    PA_ADD_OPTION(LEAST_IVS);
    PA_ADD_OPTION(SHINY);
    PA_ADD_OPTION(PLAYER_IDS);
    PA_ADD_OPTION(STEPS);
    PA_ADD_STATIC(TO_DO);
    PA_ADD_OPTION(NOTIFICATIONS);
}

void PokemonXdShadowRng::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    PokemonXdShadowRng_Descriptor::Stats& stats = env.current_stats<PokemonXdShadowRng_Descriptor::Stats>();

    ProControllerContext context(scope, env.console.controller<ProController>());
    if (!context->is_ready()){
        throw UserSetupError(env.logger(), "Controller is not ready.");
    }

    const XdWanted wishes = read_wishes(env.logger(), NATURE.current_value(), LEAST_IVS);
    const std::optional<uint32_t> tsv = xd_parse_tsv(PLAYER_IDS);
    if (!tsv){
        throw UserSetupError(
            env.logger(),
            "Your Trainer ID and Secret ID are two numbers from 0 to 65535, such as 12345/54321."
        );
    }
    const size_t target = TARGET.current_value();
    const XdShadow* shadow = target < xd_shadows().size() ? &xd_shadows()[target] : nullptr;
    const XdGift* gift = shadow == nullptr ? &xd_gifts()[target - xd_shadows().size()] : nullptr;
    if (SHINY && shadow != nullptr){
        throw UserSetupError(env.logger(), "A Shadow Pokemon of this game is never shiny: the game prevents it.");
    }
    if (SHINY && gift != nullptr && !gift->own_id){
        throw UserSetupError(
            env.logger(),
            "A traded Pokemon has the IDs of its first trainer. They are not known here, so when it is shiny cannot be "
            "calculated."
        );
    }
    if (SHINY && *tsv == XD_NO_TSV){
        throw UserSetupError(env.logger(), "For a shiny one, fill in your Trainer ID and Secret ID.");
    }
    if (!SHINY && wishes.nature < 0 && wishes.least_ivs == XdStats{}){
        throw UserSetupError(env.logger(), "Choose what you want first: a nature or IVs.");
    }
    TO_DO.set("Nothing: the program goes on by itself.");

    QuickBattles battles(env, context, CONSOLE, stats.rolls, *tsv);
    auto pokemon_from = [&](uint32_t state){
        return shadow != nullptr
            ? xd_shadow_pokemon(*shadow, state, battles.tracker().tsv())
            : xd_gift_pokemon(*gift, state);
    };
    auto is_shiny = [&](const XdPokemon& pokemon){
        return gift != nullptr && gift->own_id && *tsv != XD_NO_TSV
            && ((pokemon.pid >> 16) ^ (pokemon.pid & 0xffff) ^ *tsv) < 8;
    };

    battles.begin();
    const uint32_t steps = STEPS;
    const XdJump jump(steps);
    auto wanted = [&](const XdPokemon& pokemon){
        return wishes.fits(pokemon.nature, pokemon.ivs) && (!SHINY || is_shiny(pokemon));
    };
    //  How many of the numbers of steps around the setting give a wanted one.
    const uint32_t first = steps - std::min(steps, STEPS_AROUND);
    const uint32_t last = steps + STEPS_AROUND;
    auto count_around = [&](uint32_t menu){
        int ret = 0;
        for (uint32_t c = first; c <= last; c++){
            ret += wanted(pokemon_from(xd_rng_advance(menu, c)));
        }
        return ret;
    };
    XdArrival arrival = count_to(
        env, battles, TO_DO, NOTIFICATION_YOUR_TURN, NOTIFICATION_STATUS_UPDATE,
        [&](uint32_t state){ return wanted(pokemon_from(jump(state))); },
        [&](uint32_t state){ return wanted(pokemon_from(jump(state))) && count_around(state) >= SAFER_FROM; },
        EUROPEAN
    );
    stats.attempts++;
    env.update_stats();

    auto description = [&](uint32_t steps_until){
        const XdPokemon pokemon = pokemon_from(xd_rng_advance(arrival.menu, steps_until));
        return pokemon.to_str() + (is_shiny(pokemon) ? ", shiny" : "");
    };
    env.log("What comes with another number of steps:");
    for (uint32_t c = steps - std::min<uint32_t>(steps, 15); c <= steps + 30; c++){
        env.log(std::to_string(c) + " steps: " + description(c), c == steps ? COLOR_GREEN : COLOR_BLACK);
    }
    env.log(
        "Of the numbers from " + std::to_string(first) + " to " + std::to_string(last) + ", "
        + std::to_string(count_around(arrival.menu)) + " give what you want."
    );

    const std::string name = target_database().find(target)->display;
    arrival.steps.emplace_back("Load your save, without going anywhere else in the menu.");
    arrival.steps.emplace_back(
        shadow != nullptr && shadow->battle
        ? "Talk to the trainer at once and begin the battle. Snag it: " + name + "."
        : "Talk to the person at once, and take it: " + name + "."
    );
    tell_player(
        env, battles, TO_DO, NOTIFICATION_YOUR_TURN, arrival.steps,
        "Expected: " + description(steps) + ". When another one comes, look it up in the list in the "
            "log, fill in its number under Steps of the game itself, and try again without saving."
    );
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}



}
}
