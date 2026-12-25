/*  AIPlaysAll Dragon Quest Monsters: The Withered World (Dragon Quest Monsters 4)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <optional>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "CommonTools/OCR/OCR_StringNormalization.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "AIPlaysAll_Macro.h"
#include "AIPlaysAll_DragonQuestMonsters.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;


namespace{

//  This many tries in a row that do not get to the right screen: stop.
constexpr int MAX_FAILED_TRIES = 5;

//  With a picture of the loaded game: how long A may be pressed before it
//  must be there. A start of the game with a check online takes the longest.
constexpr std::chrono::seconds LOAD_LIMIT(180);

//  Red, green and blue together, 0 to 765: darker than this is a black screen
//  between two others.
constexpr double BLACK_SCREEN = 30;

//  The presses of the plans.
constexpr uint32_t PRESS_MS = 80;
constexpr uint32_t A_EVERY_MS = 1000;
//  A run counts for 60 seconds. The stick and the jumps end before that, so
//  that none of them lands on the screen with the result.
constexpr uint32_t RUN_PLAY_MS = 55000;


void press(std::vector<DqStep>& plan, DqButton button, uint32_t wait_ms, double x = 0){
    plan.push_back({button, x, 0, PRESS_MS});
    plan.push_back({DqButton::NONE, x, 0, wait_ms});
}

Button switch_button(DqButton button){
    switch (button){
    case DqButton::A:
        return BUTTON_A;
    case DqButton::B:
        return BUTTON_B;
    case DqButton::R:
        return BUTTON_R;
    case DqButton::DASH:
        return BUTTON_L;
    case DqButton::NONE:
        break;
    }
    return BUTTON_NONE;
}

void play_plan(ProControllerContext& context, const std::vector<DqStep>& plan){
    for (const DqStep& step : plan){
        pbf_controller_state(
            context, switch_button(step.button), DPAD_NONE, {step.x, step.y}, {0, 0}, Milliseconds(step.ms)
        );
    }
    context.wait_for_all_requests();
}

//  Before anything is pressed: these programs play a Pro Controller, and a
//  macro that is not there would only show after the first reload.
void check_controller(SingleSwitchProgramEnvironment& env){
    if (env.console.controller().controller_class() != ControllerClass::NintendoSwitch_ProController){
        throw UserSetupError(env.logger(), "This program plays a Pro Controller: pick that controller.");
    }
}
void check_macro(SingleSwitchProgramEnvironment& env, const std::string& name){
    if (macro_file_name(name).empty() || !Filesystem::exists(Filesystem::Path(macro_path(name)))){
        throw UserSetupError(
            env.logger(), "There is no macro \"" + name + "\" yet. Record it with the program Macro first."
        );
    }
}

}


//
//  The words on the screen.
//

std::vector<DqWords> split_words(const std::string& typed){
    //  The comma, and those of Japanese and Chinese: U+3001 and U+FF0C.
    static const std::string COMMAS[] = {",", "\xE3\x80\x81", "\xEF\xBC\x8C"};

    std::vector<DqWords> ret;
    std::string part;
    auto add = [&]{
        const size_t begin = part.find_first_not_of(" \t\r\n");
        if (begin != std::string::npos){
            DqWords words;
            words.typed = part.substr(begin, part.find_last_not_of(" \t\r\n") - begin + 1);
            words.letters = OCR::normalize_utf32(words.typed);
            if (!words.letters.empty()){
                ret.emplace_back(std::move(words));
            }
        }
        part.clear();
    };
    for (size_t c = 0; c < typed.size();){
        size_t comma = 0;
        for (const std::string& sign : COMMAS){
            if (typed.compare(c, sign.size(), sign) == 0){
                comma = sign.size();
                break;
            }
        }
        if (comma == 0){
            part += typed[c];
            c++;
        }else{
            add();
            c += comma;
        }
    }
    add();
    return ret;
}

size_t count_words(const std::u32string& text, const std::u32string& words){
    if (words.empty()){
        return 0;
    }
    const size_t length = words.size();
    const size_t allowed = length / 7;

    size_t count = 0;
    size_t start = 0;
    while (start < text.size()){
        //  row[c]: the fewest mistakes with which the first c letters of the
        //  words end at this place of the text, wherever they start.
        std::vector<size_t> row(length + 1);
        for (size_t c = 0; c <= length; c++){
            row[c] = c;
        }
        //  The best end of the first place where they are: a few letters
        //  further on there can be fewer mistakes.
        std::optional<size_t> end;
        size_t mistakes = 0;
        for (size_t at = start; at < text.size(); at++){
            size_t diagonal = row[0];
            for (size_t c = 1; c <= length; c++){
                const size_t replaced = diagonal + (text[at] == words[c - 1] ? 0 : 1);
                diagonal = row[c];
                row[c] = std::min({replaced, row[c] + 1, row[c - 1] + 1});
            }
            if (row[length] <= allowed && (!end || row[length] < mistakes)){
                end = at;
                mistakes = row[length];
            }
            if (end && (mistakes == 0 || at - *end >= allowed)){
                break;
            }
        }
        if (!end){
            break;
        }
        count++;
        start = *end + 1;
    }
    return count;
}

DqVerdict judge_screen(
    const std::string& text,
    const std::vector<DqWords>& wanted, size_t min_times,
    const std::vector<DqWords>& always
){
    const std::u32string letters = OCR::normalize_utf32(text);

    DqVerdict verdict;
    //  A letter or two are read in any picture.
    verdict.readable = letters.size() >= 3;
    verdict.right_screen = verdict.readable && std::all_of(
        always.begin(), always.end(),
        [&](const DqWords& words){ return count_words(letters, words.letters) > 0; }
    );
    if (!verdict.right_screen){
        return verdict;
    }
    for (const DqWords& words : wanted){
        const size_t times = count_words(letters, words.letters);
        if (times >= std::max<size_t>(min_times, 1)){
            verdict.found = words.typed;
            if (times > 1){
                verdict.found += " (" + std::to_string(times) + " times)";
            }
            break;
        }
    }
    return verdict;
}


//
//  The presses.
//

uint64_t plan_ms(const std::vector<DqStep>& plan){
    uint64_t total = 0;
    for (const DqStep& step : plan){
        total += step.ms;
    }
    return total;
}

std::vector<DqStep> plan_marathon_next(uint32_t ms){
    std::vector<DqStep> plan;
    for (uint32_t at = 0; at < ms; at += A_EVERY_MS){
        press(plan, DqButton::A, A_EVERY_MS - PRESS_MS);
    }
    return plan;
}

std::vector<DqStep> plan_marathon_run(const MarathonTiming& timing){
    const double x = timing.side == DqSide::RIGHT ? 1 : timing.side == DqSide::LEFT ? -1 : 0;
    const uint32_t play_ms = std::min(timing.run_ms, RUN_PLAY_MS);

    std::vector<DqStep> plan;
    uint32_t at = 0;
    //  A press, and the wait after it, as long as there is time for both.
    auto add = [&](DqButton button, uint32_t wait_ms){
        if (at + PRESS_MS + wait_ms > play_ms){
            return false;
        }
        press(plan, button, wait_ms, x);
        at += PRESS_MS + wait_ms;
        return true;
    };
    for (int burst = 0; burst < 2; burst++){
        for (uint32_t c = 0; c < timing.speed_presses; c++){
            add(DqButton::R, PRESS_MS);
        }
        if (burst == 0 && timing.speed_presses > 0){
            add(DqButton::NONE, 3000);
        }
    }
    if (timing.jump_every_ms > PRESS_MS){
        while (add(DqButton::B, timing.jump_every_ms - PRESS_MS)){}
    }
    if (at < play_ms){
        plan.push_back({DqButton::NONE, x, 0, play_ms - at});
    }
    if (play_ms < timing.run_ms){
        plan.push_back({DqButton::NONE, 0, 0, timing.run_ms - play_ms});
    }
    return plan;
}

std::vector<DqStep> plan_training_lap(DqDirection away, uint32_t out_ms, DqAfterBattle presses){
    const double x = away == DqDirection::RIGHT ? 1 : away == DqDirection::LEFT ? -1 : 0;
    const double y = away == DqDirection::UP ? 1 : away == DqDirection::DOWN ? -1 : 0;

    std::vector<DqStep> plan;
    plan.push_back({DqButton::DASH, x, y, out_ms});
    plan.push_back({DqButton::DASH, -x, -y, 2 * out_ms});
    plan.push_back({DqButton::NONE, 0, 0, 200});
    for (int c = 0; c < 3; c++){
        if (presses != DqAfterBattle::ONLY_B){
            press(plan, DqButton::A, 400);
        }
        if (presses != DqAfterBattle::ONLY_A){
            press(plan, DqButton::B, 400);
        }
    }
    return plan;
}


void add_dragon_quest_monsters_programs(std::vector<PanelEntry>& list){
    list.emplace_back("---- The Withered World ----");
    list.emplace_back(std::make_unique<DqmReloadUntilFound_Descriptor>());
    list.emplace_back(std::make_unique<DqmMonsterMarathons_Descriptor>());
    list.emplace_back(std::make_unique<DqmAutoBattleTraining_Descriptor>());
}



//
//  Reload Until Found
//

DqmReloadUntilFound_Descriptor::DqmReloadUntilFound_Descriptor()
    : SingleSwitchProgramDescriptor(
        "DragonQuestMonsters4:ReloadUntilFound",
        "DQ Monsters 4", "Reload Until Found",
        "",
        "Load your save again and again until the screen shows what you want: the right personality after a "
        "Synthesis, or more Metal King Slimes in one battle.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct DqmReloadUntilFound_Descriptor::Stats : public StatsTracker{
    Stats()
        : tries(m_stats["Tries"])
        , found(m_stats["Found"])
        , failed(m_stats["Wrong Screen"])
    {
        m_display_order.emplace_back("Tries");
        m_display_order.emplace_back("Found");
        m_display_order.emplace_back("Wrong Screen", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& tries;
    std::atomic<uint64_t>& found;
    std::atomic<uint64_t>& failed;
};
std::unique_ptr<StatsTracker> DqmReloadUntilFound_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> DqmReloadUntilFound_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<DqmReloadUntilFound>();
}


DqmReloadUntilFound::DqmReloadUntilFound()
    : HOW_TO(
        "<b>Turn Autosave off first</b>, in the options of the game. The game has one save: with Autosave on it "
        "saves over it, and there is nothing left to go back to.<br><br>"
        "<b>Before you start:</b> save by hand at the place where a try begins, for example at the Roots of "
        "Creation with both parents ready, or close to the Metal King Slimes. Load that save, and record one "
        "try with the program Macro: from the loaded game to the screen with the answer (the personality of the "
        "new monster, the names in the battle). Stop recording there. Then start this program while the game is "
        "running. <b>It begins by loading your save, so what you did after it is lost.</b><br><br>"
        "Every try loads the save, plays your macro and reads the screen. When your words are there, the program "
        "stops and leaves the game as it is: save it yourself. The program never saves, so your macro must not "
        "do it either.<br><br>"
        "Experimental: not tried on a Switch yet, and made without pictures of the game. Watch the first tries."
    )
    , LANGUAGE(
        "<b>Game Language:</b>",
        {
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
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , MACRO(
        false,
        "<b>Macro of one try:</b><br>The name of the macro, as saved in Macro.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "synthesis"
    )
    , WANTED(
        false,
        "<b>Words to look for:</b><br>As the game writes them, with a comma between them. One of them is enough.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "Daredevil, Hotspur"
    )
    , MIN_TIMES(
        "<b>How often:</b><br>How often one of them must be on the screen. For example 3 with the name of a "
        "monster, to wait for a battle with three of them.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 20
    )
    , AREA(
        "<b>Where to look:</b><br>Only this part of the screen is read. A part is quicker, and keeps other text out.",
        {
            {Area::WHOLE,   "whole",    "Whole screen"},
            {Area::LEFT,    "left",     "Left half"},
            {Area::RIGHT,   "right",    "Right half"},
            {Area::TOP,     "top",      "Top half"},
            {Area::BOTTOM,  "bottom",   "Bottom half"},
            {Area::MIDDLE,  "middle",   "Middle"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Area::WHOLE
    )
    , ALWAYS_THERE(
        false,
        "<b>Words that are always there:</b><br>Optional: what that screen says in every try, such as the name of "
        "the new monster. The program then notices when a macro ended somewhere else.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        ""
    )
    , READ_SECONDS(
        "<b>Time to read (seconds):</b><br>How long the program looks for the words after the macro.",
        LockMode::LOCK_WHILE_RUNNING,
        5, 1, 120
    )
    , BACK_MACRO(
        false,
        "<b>Macro back to the title screen:</b><br>Optional and quicker: a macro that leaves the screen with the "
        "answer and picks Exit to Title. Without it the program closes the game and starts it again.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        ""
    )
    , TITLE_SECONDS(
        "<b>Press A on the title screen (seconds):</b><br>From the start of the game, or from the title screen, "
        "until Continue is picked. Too long, and the last presses land in the loaded game.",
        LockMode::LOCK_WHILE_RUNNING,
        45, 1, 600
    )
    , LOAD_SECONDS(
        "<b>Wait for the save to load (seconds):</b><br>After the last A.",
        LockMode::LOCK_WHILE_RUNNING,
        10, 0, 120
    )
    , LOADED_PICTURE(
        false,
        "<b>Picture of the loaded game:</b><br>Optional and surer than the two times above: the name of a goal "
        "picture that you saved with Macro when your save had just loaded. A is then pressed until the screen "
        "looks like it.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        ""
    )
    , PICTURE_DIFFERENCE(
        "<b>Difference from that picture (%):</b><br>How much of it may look different.",
        LockMode::LOCK_WHILE_RUNNING,
        10, 0, 50
    )
    , MAX_TRIES(
        "<b>Stop after this many tries:</b><br>0 goes on until the words are found.",
        LockMode::UNLOCK_WHILE_RUNNING,
        0, 0, 60000
    )
    , KEEP_PICTURES(
        "<b>Pictures to keep:</b><br>One of the last screen of every try, in Screenshots/ResetPictures, with a "
        "page (index.html) that shows them all. The oldest go first; 0 keeps none."
    )
    , NOTIFICATION_FOUND("Found", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_FOUND,
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(MACRO);
    PA_ADD_OPTION(WANTED);
    PA_ADD_OPTION(MIN_TIMES);
    PA_ADD_OPTION(AREA);
    PA_ADD_OPTION(ALWAYS_THERE);
    PA_ADD_OPTION(READ_SECONDS);
    PA_ADD_OPTION(BACK_MACRO);
    PA_ADD_OPTION(TITLE_SECONDS);
    PA_ADD_OPTION(LOAD_SECONDS);
    PA_ADD_OPTION(LOADED_PICTURE);
    PA_ADD_OPTION(PICTURE_DIFFERENCE);
    PA_ADD_OPTION(MAX_TRIES);
    PA_ADD_OPTION(KEEP_PICTURES);
    PA_ADD_OPTION(NOTIFICATIONS);
}

ImageFloatBox DqmReloadUntilFound::area() const{
    switch (AREA){
    case Area::LEFT:
        return ImageFloatBox(0, 0, 0.5, 1);
    case Area::RIGHT:
        return ImageFloatBox(0.5, 0, 0.5, 1);
    case Area::TOP:
        return ImageFloatBox(0, 0, 1, 0.5);
    case Area::BOTTOM:
        return ImageFloatBox(0, 0.5, 1, 0.5);
    case Area::MIDDLE:
        return ImageFloatBox(0.25, 0.25, 0.5, 0.5);
    case Area::WHOLE:
        break;
    }
    return ImageFloatBox(0, 0, 1, 1);
}

std::string DqmReloadUntilFound::load_save(
    SingleSwitchProgramEnvironment& env, CancellableScope& scope, MacroGoal* loaded
){
    const std::string back_macro = BACK_MACRO;
    if (!back_macro.empty()){
        play_macro_once(env, scope, back_macro, 100);
    }

    ProControllerContext context(scope, env.console.controller<ProController>());
    if (back_macro.empty()){
        go_home(env.console, context);
        from_home_close_and_reopen_game(env.console, context, true);
    }

    if (loaded == nullptr){
        const uint32_t presses = (uint16_t)TITLE_SECONDS;
        for (uint32_t c = 0; c < presses; c++){
            pbf_press_button(context, BUTTON_A, Milliseconds(PRESS_MS), Milliseconds(1000 - PRESS_MS));
        }
        pbf_wait(context, std::chrono::seconds((uint16_t)LOAD_SECONDS));
        context.wait_for_all_requests();
        return "";
    }

    //  Until two looks in a row show it. No A while it is there or while the
    //  screen is black: that press would land in the loaded game.
    const double most = (uint8_t)PICTURE_DIFFERENCE / 100.;
    double closest = MACRO_GOAL_NO_PICTURE;
    int looks = 0;
    const WallClock limit = current_time() + LOAD_LIMIT;
    while (current_time() < limit){
        const VideoSnapshot screen = env.console.video().snapshot();
        const double difference = screen ? macro_goal_difference(*loaded, *screen.frame) : MACRO_GOAL_NO_PICTURE;
        closest = std::min(closest, difference);
        if (difference <= most){
            looks++;
            if (looks >= 2){
                return "";
            }
            context.wait_for(Milliseconds(500));
            continue;
        }
        looks = 0;
        if (!screen || image_stats(*screen.frame).average.sum() < BLACK_SCREEN){
            context.wait_for(Milliseconds(500));
            continue;
        }
        pbf_press_button(context, BUTTON_A, Milliseconds(PRESS_MS), Milliseconds(1000 - PRESS_MS));
        context.wait_for_all_requests();
    }
    std::string failed = "the picture of the loaded game did not come";
    if (closest <= 1){
        failed += " (the closest screen differed " + std::to_string((int)(closest * 100 + 0.5)) + "%)";
    }
    return failed;
}

void DqmReloadUntilFound::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    DqmReloadUntilFound_Descriptor::Stats& stats = env.current_stats<DqmReloadUntilFound_Descriptor::Stats>();

    //  Everything that can be wrong is looked at before the save is loaded.
    check_controller(env);
    const std::string macro = MACRO;
    if (macro.empty()){
        throw UserSetupError(env.logger(), "Record one try with Macro first, and fill in its name.");
    }
    check_macro(env, macro);
    const std::string back_macro = BACK_MACRO;
    if (!back_macro.empty()){
        check_macro(env, back_macro);
    }
    const std::vector<DqWords> wanted = split_words(WANTED);
    if (wanted.empty()){
        throw UserSetupError(env.logger(), "Fill in the words to look for.");
    }
    const std::vector<DqWords> always = split_words(ALWAYS_THERE);

    const VideoSnapshot before = env.console.video().snapshot();
    if (!before){
        throw UserSetupError(env.logger(), "There is no picture of the console: check the capture card.");
    }
    std::optional<MacroGoal> loaded;
    const std::string loaded_picture = LOADED_PICTURE;
    if (!loaded_picture.empty()){
        loaded = load_macro_goal(env.logger(), loaded_picture, *before.frame);
    }

    //  The first text takes the longest (the model is loaded, for some
    //  languages downloaded): now, and not in the middle of a try.
    const Language language = LANGUAGE;
    OCR::ensure_ocr_instances(language, 1);
    OCR::ocr_read(language, extract_box_reference(*before.frame, area()), OCR::PageSegMode::AUTO);

    ResetPictures pictures(env.console, "DQM4-ReloadUntilFound", KEEP_PICTURES);
    int failed_tries = 0;
    for (uint64_t attempt = 1;; attempt++){
        const uint64_t max_tries = (uint16_t)MAX_TRIES;
        if (max_tries != 0 && attempt > max_tries){
            env.log("Not found in " + std::to_string(max_tries) + " tries.", COLOR_ORANGE);
            break;
        }
        env.log("Try " + std::to_string(attempt), COLOR_PURPLE);
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

        std::string failed = load_save(env, scope, loaded ? &*loaded : nullptr);

        DqVerdict verdict;
        VideoSnapshot screen;
        std::string text;
        if (failed.empty()){
            play_macro_once(env, scope, macro, 100);

            //  Text can come letter by letter: look until the time is over.
            const WallClock end = current_time() + std::chrono::seconds((uint16_t)READ_SECONDS);
            do{
                scope.wait_for(std::chrono::milliseconds(300));
                VideoSnapshot now = env.console.video().snapshot();
                if (!now){
                    continue;
                }
                screen = std::move(now);
                text = OCR::ocr_read(
                    language, extract_box_reference(*screen.frame, area()), OCR::PageSegMode::AUTO
                );
                const DqVerdict look = judge_screen(text, wanted, (uint8_t)MIN_TIMES, always);
                verdict.readable |= look.readable;
                verdict.right_screen |= look.right_screen;
                verdict.found = look.found;
            }while (verdict.found.empty() && current_time() < end);

            std::replace(text.begin(), text.end(), '\n', ' ');
            env.log("On the screen: " + text);
            if (screen){
                pictures.add(*screen.frame);
            }
            if (!verdict.readable){
                failed = "there was no text on the screen after the macro";
            }else if (!verdict.right_screen){
                failed = "the words that are always there were not on the screen after the macro";
            }
        }

        stats.tries++;
        if (!failed.empty()){
            stats.failed++;
            env.update_stats();
            env.log("This try did not get to the right screen: " + failed + ".", COLOR_RED);
            if (++failed_tries >= MAX_FAILED_TRIES){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::NO_ERROR_REPORT,
                    std::to_string(MAX_FAILED_TRIES) + " tries in a row did not get to the right screen. The last "
                        "one: " + failed + ". Watch one try: the macro has to start in the loaded game and to end on "
                        "the screen with the answer.",
                    env.console
                );
            }
            continue;
        }
        failed_tries = 0;

        if (!verdict.found.empty()){
            stats.found++;
            env.update_stats();
            const std::string found = verdict.found + ". The game waits on this screen. It is not saved yet.";
            env.log("Found: " + found, COLOR_GREEN);
            send_program_notification(
                env, NOTIFICATION_FOUND, COLOR_GREEN,
                "Found", {{"On the screen:", found}}, "", *screen.frame, true
            );
            break;
        }
        env.update_stats();
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}



//
//  Monster Marathons
//

DqmMonsterMarathons_Descriptor::DqmMonsterMarathons_Descriptor()
    : SingleSwitchProgramDescriptor(
        "DragonQuestMonsters4:MonsterMarathons",
        "DQ Monsters 4", "Monster Marathons",
        "",
        "Play the runs of the Monster Marathons (paid extra content) one after the other, at the highest speed.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::NONE,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct DqmMonsterMarathons_Descriptor::Stats : public StatsTracker{
    Stats()
        : runs(m_stats["Runs"])
    {
        m_display_order.emplace_back("Runs");
    }

    std::atomic<uint64_t>& runs;
};
std::unique_ptr<StatsTracker> DqmMonsterMarathons_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> DqmMonsterMarathons_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<DqmMonsterMarathons>();
}


DqmMonsterMarathons::DqmMonsterMarathons()
    : HOW_TO(
        "<b>Before you start:</b> choose the team at the Paddock and play one run by hand. Players put a large "
        "Bubble Slime or a Liquid Metal Slime in front: it survives a run at the highest speed. Start this "
        "program on the screen with the result of that run.<br><br>"
        "Every round presses A until the next run begins, raises the speed with R, keeps to one side of the road "
        "and waits until the run is over. If A alone does not lead to the next run, record the way there with "
        "Macro and fill in its name below.<br><br>"
        "Experimental: not tried on a Switch yet. The program does not look at the screen, so watch the first runs "
        "and change the times when it is too early or too late."
    )
    , RUNS(
        "<b>Runs:</b><br>How many runs to play.",
        LockMode::LOCK_WHILE_RUNNING,
        50, 1, 9999
    )
    , SIDE(
        "<b>Side of the road:</b>",
        {
            {DqSide::RIGHT,     "right",    "Right"},
            {DqSide::LEFT,      "left",     "Left"},
            {DqSide::MIDDLE,    "middle",   "Do not steer"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        DqSide::RIGHT
    )
    , SPEED_PRESSES(
        "<b>Speed:</b><br>How often R is pressed. Each press adds 0.1: 10 is the highest speed (2.0), 0 the normal one.",
        LockMode::LOCK_WHILE_RUNNING,
        10, 0, 10
    )
    , JUMP_EVERY_MS(
        "<b>Jump every (ms):</b><br>Press B this often during a run. 0: never.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 20000
    )
    , NEXT_SECONDS(
        "<b>Between two runs (seconds):</b><br>How long A is pressed, from the result to the start of the next run.",
        LockMode::LOCK_WHILE_RUNNING,
        15, 1, 120
    )
    , NEXT_MACRO(
        false,
        "<b>Macro to the next run:</b><br>Optional: the name of a macro from the result to the start of the next "
        "run. It is played instead of the presses of A.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        ""
    )
    , RUN_SECONDS(
        "<b>Length of a run (seconds):</b><br>A run lasts 60 seconds at any speed. The rest is for the result to "
        "come up.",
        LockMode::LOCK_WHILE_RUNNING,
        65, 60, 300
    )
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(RUNS);
    PA_ADD_OPTION(SIDE);
    PA_ADD_OPTION(SPEED_PRESSES);
    PA_ADD_OPTION(JUMP_EVERY_MS);
    PA_ADD_OPTION(NEXT_SECONDS);
    PA_ADD_OPTION(NEXT_MACRO);
    PA_ADD_OPTION(RUN_SECONDS);
}

void DqmMonsterMarathons::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    DqmMonsterMarathons_Descriptor::Stats& stats = env.current_stats<DqmMonsterMarathons_Descriptor::Stats>();

    check_controller(env);
    const std::string next_macro = NEXT_MACRO;
    if (!next_macro.empty()){
        check_macro(env, next_macro);
    }

    MarathonTiming timing;
    timing.side = SIDE;
    timing.speed_presses = (uint8_t)SPEED_PRESSES;
    timing.jump_every_ms = (uint16_t)JUMP_EVERY_MS;
    timing.run_ms = (uint32_t)(uint16_t)RUN_SECONDS * 1000;
    const std::vector<DqStep> next = plan_marathon_next((uint32_t)(uint16_t)NEXT_SECONDS * 1000);
    const std::vector<DqStep> run = plan_marathon_run(timing);

    const uint16_t runs = RUNS;
    for (uint16_t c = 0; c < runs; c++){
        env.log("Run " + std::to_string(c + 1) + " of " + std::to_string(runs) + ".", COLOR_BLUE);
        if (!next_macro.empty()){
            play_macro_once(env, scope, next_macro, 100);
        }
        ProControllerContext context(scope, env.console.controller<ProController>());
        if (next_macro.empty()){
            play_plan(context, next);
        }
        play_plan(context, run);
        stats.runs++;
        env.update_stats();
    }
    env.log("The runs are over.", COLOR_BLUE);
}



//
//  Auto-Battle Training
//

DqmAutoBattleTraining_Descriptor::DqmAutoBattleTraining_Descriptor()
    : SingleSwitchProgramDescriptor(
        "DragonQuestMonsters4:AutoBattleTraining",
        "DQ Monsters 4", "Auto-Battle Training",
        "",
        "Walk up and down among wild monsters while the game's Auto-Battle fights, for experience and gold.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::NONE,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct DqmAutoBattleTraining_Descriptor::Stats : public StatsTracker{
    Stats()
        : laps(m_stats["Laps"])
    {
        m_display_order.emplace_back("Laps");
    }

    std::atomic<uint64_t>& laps;
};
std::unique_ptr<StatsTracker> DqmAutoBattleTraining_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> DqmAutoBattleTraining_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<DqmAutoBattleTraining>();
}


DqmAutoBattleTraining::DqmAutoBattleTraining()
    : HOW_TO(
        "<b>Set these options of the game first:</b> Auto-Battle on, Battle Speed on Fast (it comes with the story), "
        "Motion Sickness Prevention on Type B, so that the camera stays where it is, and Name After Scout on "
        "Skip.<br><br>"
        "<b>Before you start:</b> stand with your back against a wall or a cliff that you cannot fall from, with "
        "wild monsters in front of you that your team beats easily. The program walks away from the wall and back "
        "to it, again and again. Close to the Roots of Creation is a good place: coming near them heals the team.<br><br>"
        "The program does not heal and does not look at the screen. If the whole team faints, you lose half of your "
        "gold and stand at the Roots of Creation, and the program walks on there.<br><br>"
        "Experimental: not tried on a Switch yet. Watch the first battles."
    )
    , MINUTES(
        "<b>Minutes:</b><br>How long to go on.",
        LockMode::LOCK_WHILE_RUNNING,
        60, 1, 1440
    )
    , AWAY(
        "<b>Away from the wall:</b><br>The direction on the screen in which the monsters are.",
        {
            {DqDirection::UP,       "up",       "Up"},
            {DqDirection::DOWN,     "down",     "Down"},
            {DqDirection::LEFT,     "left",     "Left"},
            {DqDirection::RIGHT,    "right",    "Right"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        DqDirection::UP
    )
    , OUT_MS(
        "<b>Walk away from the wall (ms):</b><br>The way back takes twice as long, so that a battle on the way does "
        "not leave you further and further from the wall.",
        LockMode::LOCK_WHILE_RUNNING,
        2000, 200, 20000
    )
    , AFTER_BATTLE(
        "<b>After a battle:</b><br>What is pressed through the results. When the game asks something, A usually says "
        "yes and B no.",
        {
            {DqAfterBattle::A_AND_B,    "a-and-b",  "A and B"},
            {DqAfterBattle::ONLY_A,     "a",        "Only A"},
            {DqAfterBattle::ONLY_B,     "b",        "Only B"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        DqAfterBattle::A_AND_B
    )
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(MINUTES);
    PA_ADD_OPTION(AWAY);
    PA_ADD_OPTION(OUT_MS);
    PA_ADD_OPTION(AFTER_BATTLE);
}

void DqmAutoBattleTraining::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    DqmAutoBattleTraining_Descriptor::Stats& stats = env.current_stats<DqmAutoBattleTraining_Descriptor::Stats>();

    check_controller(env);
    const std::vector<DqStep> lap = plan_training_lap(AWAY, (uint16_t)OUT_MS, AFTER_BATTLE);

    env.log("Training for " + std::to_string((uint16_t)MINUTES) + " minutes.", COLOR_BLUE);
    const WallClock end = current_time() + std::chrono::minutes((uint16_t)MINUTES);
    ProControllerContext context(scope, env.console.controller<ProController>());
    while (current_time() < end){
        play_plan(context, lap);
        stats.laps++;
        env.update_stats();
    }
    env.log("The time is over.", COLOR_BLUE);
}



//
//  The tests.
//

namespace{

class Test_DragonQuestMonsters_Words : public UnitTest{
public:
    Test_DragonQuestMonsters_Words()
        : UnitTest("AIPlaysAll::DragonQuestMonsters - the words on the screen")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        auto count = [](const std::string& text, const std::string& words){
            return count_words(OCR::normalize_utf32(text), OCR::normalize_utf32(words));
        };

        //  What is typed.
        check(split_words("").empty() && split_words(" , ,, - ").empty(), "nothing to look for");
        const std::vector<DqWords> two = split_words(" Daredevil,Cool Dude , ");
        check(two.size() == 2, "two things to look for: " + std::to_string(two.size()));
        if (two.size() == 2){
            check(two[0].typed == "Daredevil" && two[1].typed == "Cool Dude", "without the spaces around them");
            check(two[1].letters == OCR::normalize_utf32("COOL DUDE"), "capitals and spaces do not count");
        }
        //  "Kuuru, kireru" in katakana, with a Japanese comma.
        const std::vector<DqWords> japanese = split_words(
            "\xE3\x82\xAF\xE3\x83\xBC\xE3\x83\xAB\xE3\x80\x81\xE3\x82\xAD\xE3\x83\xAC\xE3\x83\xAB"
        );
        check(japanese.size() == 2, "a Japanese comma parts them too: " + std::to_string(japanese.size()));

        //  How often.
        check(count("", "Daredevil") == 0, "an empty screen");
        check(count("Personality\nDaredevil", "") == 0, "no words are nowhere");
        check(count("Personality\nDaredevil", "daredevil") == 1, "one personality");
        check(count("Metal King Slime A\nMetal King Slime B\nMetal King Slime C", "Metal King Slime") == 3, "three slimes");
        check(count("Metal Slime\nMetal Slime\nLiquid Metal Slime", "Metal King Slime") == 0, "other slimes");
        check(count("SlimeSlimeSlime", "Slime") == 3, "close together");
        check(count("aaaa", "aa") == 2, "without overlap");

        //  Mistakes of the reading: one in seven letters.
        check(count("Metal Klng Sllme", "Metal King Slime") == 1, "letters that look the same");
        check(count("Metal Kinq Slime", "Metal King Slime") == 1, "one wrong letter");
        check(count("Metal Kin Slime", "Metal King Slime") == 1, "one letter missing");
        check(count("Metal Kiing Slime", "Metal King Slime") == 1, "one letter too many");
        check(count("MetaI Kxng SIxme Metal Kinq Slime", "Metal King Slime") == 2, "two with mistakes");
        check(count("Bossybxxts", "Bossyboots") == 0, "too many mistakes");
        check(count("Slxme", "Slime") == 0, "none in a short word");

        //  The verdict.
        const std::vector<DqWords> wanted = split_words("Daredevil, Hotspur");
        const std::vector<DqWords> always = split_words("Personality");
        const DqVerdict black = judge_screen("", wanted, 1, {});
        check(!black.readable && !black.right_screen && black.found.empty(), "no text");
        const DqVerdict other = judge_screen("Personality: Drudge", wanted, 1, always);
        check(other.readable && other.right_screen && other.found.empty(), "another personality");
        const DqVerdict elsewhere = judge_screen("Hotspur has learned a skill", wanted, 1, always);
        check(elsewhere.readable && !elsewhere.right_screen && elsewhere.found.empty(), "the right word on another screen");
        const DqVerdict good = judge_screen("Slime\nPersonality\nHotspur", wanted, 1, always);
        check(good.right_screen && good.found == "Hotspur", "found: " + good.found);
        check(judge_screen("Hotspur", wanted, 2, {}).found.empty(), "once is not twice");
        check(judge_screen("Hotspur Hotspur", wanted, 2, {}).found == "Hotspur (2 times)", "twice");
        check(judge_screen("Hotspur", wanted, 0, {}).found == "Hotspur", "0 times is once");
        check(judge_screen("nothing", wanted, 0, {}).found.empty(), "0 times is not everything");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

class Test_DragonQuestMonsters_Presses : public UnitTest{
public:
    Test_DragonQuestMonsters_Presses()
        : UnitTest("AIPlaysAll::DragonQuestMonsters - the presses of a marathon and of the training")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        auto presses = [](const std::vector<DqStep>& plan, DqButton button){
            return (size_t)std::count_if(
                plan.begin(), plan.end(), [&](const DqStep& step){ return step.button == button; }
            );
        };

        //  From the result to the next run.
        const std::vector<DqStep> next = plan_marathon_next(15000);
        check(plan_ms(next) == 15000, "15 seconds of A: " + std::to_string(plan_ms(next)));
        check(presses(next, DqButton::A) == 15, "one A a second");
        check(plan_marathon_next(0).empty(), "no time, no A");

        //  A run.
        MarathonTiming timing;
        const std::vector<DqStep> run = plan_marathon_run(timing);
        check(plan_ms(run) == timing.run_ms, "the time of a run: " + std::to_string(plan_ms(run)));
        check(presses(run, DqButton::R) == 20, "R to the highest speed, twice");
        check(presses(run, DqButton::B) == 0 && presses(run, DqButton::A) == 0, "nothing else");
        check(!run.empty() && run.front().x == 1 && run.back().x == 0, "to the right, and the stick back at the end");

        timing.jump_every_ms = 700;
        timing.side = DqSide::LEFT;
        const std::vector<DqStep> jumps = plan_marathon_run(timing);
        check(plan_ms(jumps) == timing.run_ms, "jumps take no extra time: " + std::to_string(plan_ms(jumps)));
        check(presses(jumps, DqButton::B) > 60, "it jumps: " + std::to_string(presses(jumps, DqButton::B)));
        uint64_t at = 0;
        uint64_t last = 0;
        for (const DqStep& step : jumps){
            if (step.button != DqButton::NONE){
                last = at + step.ms;
            }
            at += step.ms;
        }
        check(last <= 55000, "nothing is pressed when the result comes: " + std::to_string(last));
        check(!jumps.empty() && jumps.front().x == -1, "to the left");

        timing.speed_presses = 0;
        timing.jump_every_ms = 0;
        timing.side = DqSide::MIDDLE;
        for (const DqStep& step : plan_marathon_run(timing)){
            check(step.button == DqButton::NONE && step.x == 0, "the normal speed, without steering: nothing");
        }
        timing.speed_presses = 10;
        timing.run_ms = 100;
        check(plan_ms(plan_marathon_run(timing)) == 100, "a run too short for anything");

        //  A lap of the training.
        const std::vector<DqStep> lap = plan_training_lap(DqDirection::UP, 2000, DqAfterBattle::A_AND_B);
        check(lap.size() > 2 && lap[0].y == 1 && lap[1].y == -1 && lap[1].ms == 2 * lap[0].ms, "up, and back twice as long");
        check(presses(lap, DqButton::A) == 3 && presses(lap, DqButton::B) == 3, "A and B after it");
        const std::vector<DqStep> left = plan_training_lap(DqDirection::LEFT, 500, DqAfterBattle::ONLY_B);
        check(left.size() > 2 && left[0].x == -1 && left[0].y == 0 && left[1].x == 1, "left and back");
        check(presses(left, DqButton::A) == 0 && presses(left, DqButton::B) == 3, "only B");
        check(presses(plan_training_lap(DqDirection::DOWN, 500, DqAfterBattle::ONLY_A), DqButton::B) == 0, "only A");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_DragonQuestMonsters(UnitTestDatabase& database){
    database.add<Test_DragonQuestMonsters_Words>();
    database.add<Test_DragonQuestMonsters_Presses>();
}



}
}
