/*  AIPlaysAll Animal Crossing: New Horizons - Island Finder
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  After island-finder (https://github.com/loopwic/island-finder), MIT
 *  License, Copyright (c) 2026 Island Finder contributors.
 *
 */

#include <algorithm>
#include <atomic>
#include <cctype>
#include <deque>
#include <opencv2/imgproc.hpp>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageRGB32_OpenCV.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/OCR/OCR_NumberReader.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "AIPlaysAll_IslandFinderKeyboard.h"
#include "AIPlaysAll_IslandFinder.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;


namespace{

//  A screen counts from this confidence, two looks in a row.
constexpr double SURE = 0.58;
constexpr int LOOKS = 2;

//  Seconds.
constexpr double MAX_UNKNOWN = 12;
constexpr double MAX_WAITING = 90;
constexpr double MAX_ROUND = 15 * 60;
constexpr double RETRY_AFTER = 1.2;

constexpr int MAX_RETRIES = 3;
//  A page can come back, for example after "Is that right?".
constexpr int MAX_VISITS = 3;
//  This many presses that change nothing.
constexpr int MAX_PRESSES = 12;
constexpr double NO_CHANGE = 0.01;

//  The maps have faded in and stand still.
constexpr double MAPS_SHOWN = 0.78;
constexpr double MAPS_STILL = 0.012;
constexpr double MAX_FADE = 20;

//  Rounds in a row that do not reach the four islands.
constexpr int MAX_FAILED_ROUNDS = 5;

double seconds_now(){
    return std::chrono::duration<double>(current_time().time_since_epoch()).count();
}

cv::Mat to_bgr(const ImageViewRGB32& image){
    cv::Mat bgr;
    cv::cvtColor(to_OpenCV_ref(image), bgr, cv::COLOR_BGRA2BGR);
    return bgr;
}

}



void IslandFinderSteps::new_round(double now){
    *this = IslandFinderSteps();
    m_round_start = now;
}

//  Fill in a page once, then only press its button again when it stays.
IslandStep IslandFinderSteps::submit(IslandScreen screen, IslandDo first, IslandDo again, double now){
    const std::string name = island_screen_name(screen);
    if (m_submitted != screen){
        int& visits = m_visits[(size_t)screen];
        if (++visits > MAX_VISITS){
            return {IslandDo::RESTART, "the page \"" + name + "\" came back " + std::to_string(MAX_VISITS) + " times"};
        }
        m_submitted = screen;
        m_retries = 0;
        m_retry_at = now + RETRY_AFTER;
        return {first, name};
    }
    if (now < m_retry_at){
        return {};
    }
    if (m_retries >= MAX_RETRIES){
        return {IslandDo::RESTART, "the page \"" + name + "\" does not go away"};
    }
    m_retries++;
    m_retry_at = now + RETRY_AFTER * (1 + m_retries * 0.5);
    return {again, name + ", again"};
}

IslandStep IslandFinderSteps::go_on(IslandScreen screen, IslandDo press, const cv::Mat& picture){
    if (m_pressed != screen || island_signature_change(m_picture, picture) > NO_CHANGE){
        m_pressed = screen;
        m_picture = picture.clone();
        m_presses = 0;
    }else if (m_presses >= MAX_PRESSES){
        return {
            IslandDo::RESTART,
            std::to_string(MAX_PRESSES) + " presses changed nothing on the page \""
                + island_screen_name(screen) + "\""
        };
    }
    m_presses++;
    return {press, island_screen_name(screen)};
}

IslandStep IslandFinderSteps::look(const IslandScreenResult& seen, const cv::Mat& picture, double now){
    if (now - m_round_start > MAX_ROUND){
        return {IslandDo::RESTART, "this round takes too long"};
    }

    const bool sure = seen.confidence >= SURE;
    if (seen.screen == m_screen && sure){
        m_looks++;
    }else{
        m_screen = seen.screen;
        m_looks = sure ? 1 : 0;
    }

    //  A black or plain screen: the game loads.
    if (seen.screen == IslandScreen::NO_SIGNAL || seen.screen == IslandScreen::LOADING){
        m_unknown_since.reset();
        if (!m_waiting_since){
            m_waiting_since = now;
        }
        if (now - *m_waiting_since >= MAX_WAITING){
            return {IslandDo::RESTART, "nothing but a black or plain screen"};
        }
        return {};
    }
    m_waiting_since.reset();

    if (seen.screen == IslandScreen::UNKNOWN || !sure){
        if (!m_unknown_since){
            m_unknown_since = now;
        }
        if (now - *m_unknown_since >= MAX_UNKNOWN){
            return {IslandDo::RESTART, "a screen that the program does not know"};
        }
        return {};
    }
    m_unknown_since.reset();
    if (m_looks < LOOKS){
        return {};
    }

    if (m_submitted != seen.screen){
        m_submitted.reset();
    }
    switch (seen.screen){
    case IslandScreen::MAPS:
        return {IslandDo::READ_MAPS, ""};
    case IslandScreen::HOME_MENU:
    case IslandScreen::ACCOUNT:
        return submit(seen.screen, IslandDo::PRESS_A, IslandDo::PRESS_A, now);
    case IslandScreen::NAME_KEYBOARD:
        return submit(seen.screen, IslandDo::TYPE_NAME, IslandDo::PRESS_PLUS, now);
    case IslandScreen::BIRTHDAY:
        return submit(seen.screen, IslandDo::ENTER_BIRTHDAY, IslandDo::PRESS_PLUS, now);
    case IslandScreen::STYLE:
        return submit(seen.screen, IslandDo::CHOOSE_STYLE, IslandDo::PRESS_A, now);
    case IslandScreen::APPEARANCE:
        return submit(seen.screen, IslandDo::PRESS_PLUS, IslandDo::PRESS_PLUS, now);
    case IslandScreen::DIALOGUE:
        return go_on(seen.screen, IslandDo::PRESS_B, picture);
    case IslandScreen::CHOICE:
    case IslandScreen::STARTUP:
        return go_on(seen.screen, IslandDo::PRESS_A, picture);
    default:
        return {};
    }
}



IslandChoice::Answer IslandChoice::add(const std::array<IslandVerdict, ISLAND_MAPS>& islands){
    int best = -1;
    std::string reject;
    for (size_t c = 0; c < ISLAND_MAPS; c++){
        const bool enough = islands[c].score >= m_min_score;
        reject += islands[c].passed ? 'y' : 'n';
        reject += enough ? 'y' : 'n';
        if (islands[c].passed && enough && (best < 0 || islands[c].score > islands[best].score)){
            best = (int)c;
        }
    }
    if (best >= 0){
        m_hits = best == m_best ? m_hits + 1 : 1;
        m_best = best;
        m_reject.clear();
        m_rejects = 0;
        m_misses = 0;
        return m_hits >= m_needed ? Answer::FOUND : Answer::LOOK_AGAIN;
    }
    m_best = -1;
    m_hits = 0;
    m_misses++;
    m_rejects = reject == m_reject ? m_rejects + 1 : 1;
    m_reject = reject;
    return m_rejects >= m_needed || m_misses >= std::max(6, m_needed * 3)
        ? Answer::NONE_IS_GOOD
        : Answer::LOOK_AGAIN;
}



namespace{

bool is_letter(char c){
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}
char lower(char c){
    return (char)std::tolower((unsigned char)c);
}

struct KeyPlace{
    int column = 0;
    int row = 0;
};
KeyPlace find_key(char key){
    for (int row = 0; row < KEYBOARD_ROWS; row++){
        for (int column = 0; column < KEYBOARD_COLUMNS; column++){
            if (keyboard_key(column, row) == key){
                return {column, row};
            }
        }
    }
    return {};
}

}

bool island_name_ok(const std::string& name){
    return !name.empty() && name.size() <= 10 && std::all_of(name.begin(), name.end(), is_letter);
}

KeySteps keyboard_steps(char from, char to){
    const KeyPlace start = find_key(from);
    const KeyPlace end = find_key(to);
    return {end.column - start.column, end.row - start.row};
}

bool same_island_name(const std::string& read, const std::string& name){
    auto plain = [](const std::string& text){
        std::string out;
        for (char c : text){
            const char small = lower(c);
            if (small == '1' || small == 'i' || small == '|'){
                out += 'l';
            }else if (small == '0'){
                out += 'o';
            }else if (is_letter(small)){
                out += small;
            }
        }
        return out;
    };
    return !name.empty() && plain(read) == plain(name);
}



AcIslandFinder_Descriptor::AcIslandFinder_Descriptor()
    : SingleSwitchProgramDescriptor(
        "AnimalCrossingNH:IslandFinder",
        "Animal Crossing NH", "Island Finder",
        "",
        "Start a new game again and again until one of the four islands is as you want it.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct AcIslandFinder_Descriptor::Stats : public StatsTracker{
    Stats()
        : rounds(m_stats["Rounds"])
        , islands(m_stats["Islands"])
        , found(m_stats["Found"])
        , stuck(m_stats["Stuck"])
    {
        m_display_order.emplace_back("Rounds");
        m_display_order.emplace_back("Islands");
        m_display_order.emplace_back("Found");
        m_display_order.emplace_back("Stuck", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& rounds;
    std::atomic<uint64_t>& islands;
    std::atomic<uint64_t>& found;
    std::atomic<uint64_t>& stuck;
};
std::unique_ptr<StatsTracker> AcIslandFinder_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> AcIslandFinder_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<AcIslandFinder>();
}


AcIslandFinder::AcIslandFinder()
    : HOW_TO(
        "<b>Before you start:</b> this is only for a console without an island. With an island on it, the game "
        "goes to that island instead of to a new one. Start the game, and start this program while the game is "
        "running.<br><br>"
        "Each round starts a new game, fills in your name, birthday and style, and looks at the four maps. When "
        "one is good, the cursor is put on it and the program stops: press A yourself to take that island. The "
        "program never chooses it for you.<br><br>"
        "Experimental: not tried on a Switch yet. It reads the maps the way the project island-finder does, "
        "which was made on a Switch 2 with the game in Chinese."
    )
    , WISHES(
        "<b>What the island must have.</b> With all of them on, a good island is rare. Every one you turn off "
        "makes it come sooner. The fruit and the colour of the airport cannot be seen on the map."
    )
    , WANT_ROCKS(
        "<b>Few rocks in the sea:</b><br>One large rock beside the island, or one at each side, and no small ones.",
        LockMode::LOCK_WHILE_RUNNING, true
    )
    , WANT_AIRPORT_PLAZA(
        "<b>Airport in line with the plaza:</b><br>Both near the middle, and not too close together.",
        LockMode::LOCK_WHILE_RUNNING, true
    )
    , WANT_PENINSULA(
        "<b>Peninsula:</b><br>A block of land that sticks out in the west or the east.",
        LockMode::LOCK_WHILE_RUNNING, true
    )
    , WANT_SECRET_BEACH(
        "<b>Secret beach at a side:</b><br>The small beach in the north, where Redd's ship comes, is not in the middle.",
        LockMode::LOCK_WHILE_RUNNING, true
    )
    , WANT_BEACH(
        "<b>Even beach:</b><br>The coast in the south is a calm line.",
        LockMode::LOCK_WHILE_RUNNING, true
    )
    , WANT_RIVER_MOUTHS(
        "<b>River not twice to the south:</b><br>At most one of the two river mouths is in the south.",
        LockMode::LOCK_WHILE_RUNNING, true
    )
    , MIN_SCORE(
        "<b>Lowest score:</b><br>How well the island must do on all of these together, from 0 to 1.",
        LockMode::LOCK_WHILE_RUNNING,
        0.76, 0, 1
    )
    , NAME(
        false,
        "<b>Your name in the game:</b><br>1 to 10 letters, without signs. You cannot change it later in the game.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "Name"
    )
    , MONTH(
        "<b>Birthday, month:</b><br>You cannot change it later in the game.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 12
    )
    , DAY(
        "<b>Birthday, day:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 31
    )
    , STYLE(
        "<b>Style:</b><br>Which of the two pictures. You can change your looks later in the game.",
        {
            {Style::LEFT, "left", "Left"},
            {Style::RIGHT, "right", "Right"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Style::LEFT
    )
    , CHECK_ENTRIES(
        "<b>Check the name and the birthday:</b><br>Read them from the screen before they are confirmed. Turn "
        "this off only if the program says they are wrong while they are right.",
        LockMode::LOCK_WHILE_RUNNING, true
    )
    , MAX_ROUNDS(
        "<b>Stop after this many rounds:</b><br>0 goes on until an island is found.",
        LockMode::UNLOCK_WHILE_RUNNING,
        0, 0, 60000
    )
    , KEEP_PICTURES(
        "<b>Pictures of the maps to keep:</b><br>One of every round, in Screenshots/IslandFinder. The oldest go "
        "first; 0 keeps none.",
        LockMode::UNLOCK_WHILE_RUNNING,
        500, 0, 10000
    )
    , NOTIFICATION_FOUND("Island found", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_FOUND,
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(NAME);
    PA_ADD_OPTION(MONTH);
    PA_ADD_OPTION(DAY);
    PA_ADD_OPTION(STYLE);
    PA_ADD_STATIC(WISHES);
    PA_ADD_OPTION(WANT_ROCKS);
    PA_ADD_OPTION(WANT_AIRPORT_PLAZA);
    PA_ADD_OPTION(WANT_PENINSULA);
    PA_ADD_OPTION(WANT_SECRET_BEACH);
    PA_ADD_OPTION(WANT_BEACH);
    PA_ADD_OPTION(WANT_RIVER_MOUTHS);
    PA_ADD_OPTION(MIN_SCORE);
    PA_ADD_OPTION(CHECK_ENTRIES);
    PA_ADD_OPTION(MAX_ROUNDS);
    PA_ADD_OPTION(KEEP_PICTURES);
    PA_ADD_OPTION(NOTIFICATIONS);
}

IslandWishes AcIslandFinder::wishes() const{
    //  In the order of IslandFactor.
    return {
        WANT_ROCKS, WANT_AIRPORT_PLAZA, WANT_PENINSULA, WANT_SECRET_BEACH, WANT_BEACH, WANT_RIVER_MOUTHS
    };
}



std::string AcIslandFinder::type_name(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    std::string name = NAME;
    std::transform(name.begin(), name.end(), name.begin(), lower);

    //  The key that is lit, or 0. The picture is a bit behind the presses.
    auto lit = [&]{
        pbf_wait(context, Milliseconds(200));
        context.wait_for_all_requests();
        const VideoSnapshot screen = env.console.video().snapshot();
        return screen ? lit_keyboard_key(to_bgr(*screen.frame)) : (char)0;
    };

    std::string read;
    for (int attempt = 0; attempt < MAX_RETRIES; attempt++){
        for (int c = 0; c < 10; c++){
            pbf_press_button(context, BUTTON_B, Milliseconds(48), Milliseconds(48));
        }
        char cursor = lit();
        if (cursor == 0){
            env.log("The lit key is not recognised. Taken for the first one.", COLOR_ORANGE);
            cursor = '1';
        }
        for (char letter : name){
            //  Go there, look, and go on from where it is when it is not
            //  there.
            for (int look = 0; look < MAX_RETRIES && cursor != letter; look++){
                const KeySteps steps = keyboard_steps(cursor, letter);
                for (int c = 0; c < std::abs(steps.down); c++){
                    pbf_press_dpad(context, steps.down > 0 ? DPAD_DOWN : DPAD_UP, Milliseconds(48), Milliseconds(72));
                }
                for (int c = 0; c < std::abs(steps.right); c++){
                    pbf_press_dpad(context, steps.right > 0 ? DPAD_RIGHT : DPAD_LEFT, Milliseconds(48), Milliseconds(72));
                }
                const char now = lit();
                cursor = now == 0 ? letter : now;
            }
            pbf_press_button(context, BUTTON_A, Milliseconds(48), Milliseconds(260));
        }
        context.wait_for_all_requests();
        if (!CHECK_ENTRIES){
            pbf_press_button(context, BUTTON_PLUS, Milliseconds(80), Milliseconds(500));
            return "";
        }

        context.wait_for(Milliseconds(300));
        const VideoSnapshot screen = env.console.video().snapshot();
        if (screen){
            read = OCR::ocr_read(
                Language::English, extract_box_reference(*screen.frame, ImageFloatBox(0.32, 0.20, 0.36, 0.11))
            );
            if (same_island_name(read, name)){
                env.log("The name is right: " + name, COLOR_BLUE);
                pbf_press_button(context, BUTTON_PLUS, Milliseconds(80), Milliseconds(500));
                return "";
            }
        }
        env.log("The name should be \"" + name + "\" and reads \"" + read + "\".", COLOR_ORANGE);
    }
    return "the name reads \"" + read + "\" instead of \"" + name + "\"";
}

std::string AcIslandFinder::enter_birthday(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    const int month = MONTH;
    const int day = DAY;
    //  The page opens at 1 January, on the month.
    for (int c = 1; c < month; c++){
        pbf_press_dpad(context, DPAD_UP, Milliseconds(80), Milliseconds(160));
    }
    pbf_press_dpad(context, DPAD_RIGHT, Milliseconds(80), Milliseconds(120));
    for (int c = 1; c < day; c++){
        pbf_press_dpad(context, DPAD_UP, Milliseconds(80), Milliseconds(160));
    }
    context.wait_for_all_requests();

    int read_month = -1;
    int read_day = -1;
    for (int look = 0; CHECK_ENTRIES && look < 5; look++){
        context.wait_for(Milliseconds(300));
        const VideoSnapshot screen = env.console.video().snapshot();
        if (!screen){
            continue;
        }
        read_month = OCR::read_number(
            env.logger(), extract_box_reference(*screen.frame, ImageFloatBox(0.31, 0.37, 0.08, 0.17))
        );
        read_day = OCR::read_number(
            env.logger(), extract_box_reference(*screen.frame, ImageFloatBox(0.44, 0.37, 0.08, 0.17))
        );
        if (read_month == month && read_day == day){
            break;
        }
    }
    if (CHECK_ENTRIES && (read_month != month || read_day != day)){
        return "the birthday reads month " + std::to_string(read_month) + ", day " + std::to_string(read_day)
            + " instead of month " + std::to_string(month) + ", day " + std::to_string(day);
    }
    pbf_press_button(context, BUTTON_PLUS, Milliseconds(80), Milliseconds(500));
    return "";
}


std::string AcIslandFinder::go_to_maps(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    IslandFinderSteps steps;
    steps.new_round(seconds_now());
    std::string last;
    while (true){
        context.wait_for_all_requests();
        context.wait_for(Milliseconds(250));
        const VideoSnapshot screen = env.console.video().snapshot();
        IslandScreenResult seen{IslandScreen::NO_SIGNAL, 1};
        cv::Mat picture;
        if (screen){
            const cv::Mat bgr = to_bgr(*screen.frame);
            cv::Mat small;
            cv::resize(bgr, small, cv::Size(640, 360), 0, 0, cv::INTER_AREA);
            seen = read_island_screen(small);
            picture = island_screen_signature(bgr);
        }
        const IslandStep step = steps.look(seen, picture, seconds_now());
        if (!step.why.empty() && step.why != last){
            env.log("Screen: " + step.why);
            last = step.why;
        }
        std::string failed;
        switch (step.what){
        case IslandDo::WAIT:
            break;
        case IslandDo::PRESS_A:
            pbf_press_button(context, BUTTON_A, Milliseconds(200), Milliseconds(100));
            break;
        case IslandDo::PRESS_B:
            //  Held a bit: the talk goes faster with B down.
            pbf_press_button(context, BUTTON_B, Milliseconds(184), Milliseconds(40));
            break;
        case IslandDo::PRESS_PLUS:
            pbf_press_button(context, BUTTON_PLUS, Milliseconds(80), Milliseconds(500));
            break;
        case IslandDo::TYPE_NAME:
            failed = type_name(env, context);
            break;
        case IslandDo::ENTER_BIRTHDAY:
            failed = enter_birthday(env, context);
            break;
        case IslandDo::CHOOSE_STYLE:
            pbf_press_dpad(
                context, STYLE == Style::LEFT ? DPAD_LEFT : DPAD_RIGHT, Milliseconds(80), Milliseconds(144)
            );
            pbf_press_button(context, BUTTON_A, Milliseconds(80), Milliseconds(550));
            break;
        case IslandDo::READ_MAPS:
            return "";
        case IslandDo::RESTART:
            return step.why;
        }
        if (!failed.empty()){
            return failed;
        }
    }
}


void AcIslandFinder::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    AcIslandFinder_Descriptor::Stats& stats = env.current_stats<AcIslandFinder_Descriptor::Stats>();
    const std::string name = NAME;
    if (!island_name_ok(name)){
        throw UserSetupError(env.logger(), "Fill in your name in the game: 1 to 10 letters, without signs or spaces.");
    }
    const IslandWishes wanted = wishes();
    const std::string folder = SCREENSHOTS_PATH() + "IslandFinder/" + now_to_filestring() + "/";
    std::deque<std::string> pictures;

    int failed_rounds = 0;
    for (uint64_t round = 1;; round++){
        const uint64_t max_rounds = (uint16_t)MAX_ROUNDS;
        if (max_rounds != 0 && round > max_rounds){
            env.log("No good island in " + std::to_string(max_rounds) + " rounds.", COLOR_ORANGE);
            break;
        }
        env.log("Round " + std::to_string(round), COLOR_PURPLE);
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

        go_home(env.console, context);
        from_home_close_and_reopen_game(env.console, context, true);
        std::string failed = go_to_maps(env, context);

        //  Wait until the maps have faded in and stand still, then read them.
        IslandChoice choice(MIN_SCORE, 3);
        IslandChoice::Answer answer = IslandChoice::Answer::LOOK_AGAIN;
        std::array<IslandVerdict, ISLAND_MAPS> islands;
        VideoSnapshot screen;
        cv::Mat before;
        int still = 0;
        const double start = seconds_now();
        while (failed.empty() && answer == IslandChoice::Answer::LOOK_AGAIN){
            context.wait_for_all_requests();
            context.wait_for(Milliseconds(250));
            screen = env.console.video().snapshot();
            if (seconds_now() - start > MAX_FADE){
                failed = "the four maps do not stand still";
                break;
            }
            if (!screen){
                continue;
            }
            const cv::Mat bgr = to_bgr(*screen.frame);
            const cv::Mat now = island_maps_signature(bgr);
            const bool same = island_signature_change(before, now) <= MAPS_STILL;
            before = now;
            still = same && island_maps_shown(bgr) >= MAPS_SHOWN ? still + 1 : 0;
            if (still < 2){
                continue;
            }
            for (size_t c = 0; c < ISLAND_MAPS; c++){
                const IslandMapResult map = read_island_map(crop_island_map(bgr, c));
                islands[c] = judge_island(map, wanted);
                if (still == 2){
                    env.log(
                        "Island " + std::to_string(c + 1) + ": " + tostr_fixed(islands[c].score * 100, 0) + "%. "
                            + describe_island(map, wanted),
                        islands[c].passed ? COLOR_BLUE : COLOR_BLACK
                    );
                }
            }
            answer = choice.add(islands);
        }

        stats.rounds++;
        if (!failed.empty()){
            stats.stuck++;
            env.update_stats();
            env.log("This round did not reach the islands: " + failed, COLOR_RED);
            if (++failed_rounds >= MAX_FAILED_ROUNDS){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::NO_ERROR_REPORT,
                    std::to_string(MAX_FAILED_ROUNDS) + " rounds in a row did not reach the four islands. The last one: "
                        + failed + ".",
                    env.console
                );
            }
            continue;
        }
        failed_rounds = 0;
        stats.islands += ISLAND_MAPS;

        const size_t keep = (uint16_t)KEEP_PICTURES;
        if (keep > 0){
            const std::string path = folder + "round-" + tostr_padded(5, round) + ".jpg";
            if (screen.frame->scale_to(1280, 720).save(path)){
                pictures.push_back(path);
            }
        }
        while (pictures.size() > keep){
            Filesystem::remove_no_throw(Filesystem::Path(pictures.front()));
            pictures.pop_front();
        }

        if (answer == IslandChoice::Answer::FOUND){
            const size_t found = choice.found();
            //  The cursor starts at the upper left.
            if (found >= 2){
                pbf_press_dpad(context, DPAD_DOWN, Milliseconds(80), Milliseconds(200));
            }
            if (found % 2 == 1){
                pbf_press_dpad(context, DPAD_RIGHT, Milliseconds(80), Milliseconds(200));
            }
            context.wait_for_all_requests();
            stats.found++;
            env.update_stats();
            const std::string place = std::string(found < 2 ? "upper " : "lower ") + (found % 2 == 0 ? "left" : "right");
            const std::string text = "The " + place + " island is good (" + tostr_fixed(islands[found].score * 100, 0)
                + "%). Look at it, and press A on the controller if you want it.";
            env.log(text, COLOR_GREEN);
            send_program_notification(
                env, NOTIFICATION_FOUND, COLOR_GREEN,
                "Island found", {{"Island:", text}}, "", *screen.frame, true
            );
            break;
        }
        env.update_stats();
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}



namespace{

//  A made-up map with everything: a rock at each side, the airport below
//  the plaza, a peninsula in the west, a small beach in the north-west, a
//  river to the south and to the east. After candidate_map() of the tests
//  of island-finder.
cv::Mat made_up_map(bool twice_south, bool loose_rocks, int airport_x){
    const cv::Scalar sand(160, 220, 236);
    const cv::Scalar grass(72, 146, 78);
    const cv::Scalar river(205, 215, 151);
    const cv::Scalar rock(108, 105, 112);
    cv::Mat image(344, 480, CV_8UC3, cv::Scalar(196, 208, 148));
    auto box = [&](int x0, int y0, int x1, int y1, const cv::Scalar& color){
        image(cv::Rect(x0, y0, x1 - x0 + 1, y1 - y0 + 1)).setTo(color);
    };
    box(25, 12, 455, 330, sand);
    box(45, 30, 435, 292, grass);
    box(10, 50, 70, 73, grass);
    cv::line(image, {176, 58}, {176, 334}, river, 13);
    if (twice_south){
        cv::line(image, {176, 165}, {346, 245}, river, 13);
        cv::line(image, {346, 245}, {346, 343}, river, 13);
    }else{
        cv::line(image, {176, 165}, {470, 165}, river, 13);
    }
    box(12, 145, 37, 205, rock);
    box(443, 210, 469, 275, rock);
    if (loose_rocks){
        cv::circle(image, {18, 242}, 5, rock, -1);
        cv::circle(image, {18, 260}, 4, rock, -1);
    }
    box(45, 12, 435, 29, rock);
    box(89, 8, 121, 26, sand);
    box(224, 138, 276, 182, cv::Scalar(65, 210, 229));
    cv::circle(image, {250, 160}, 14, cv::Scalar(60, 135, 60), -1);
    cv::ellipse(image, {250, 160}, {7, 11}, 25, 0, 360, cv::Scalar(235, 241, 231), -1);
    box(airport_x - 27, 294, airport_x + 27, 334, cv::Scalar(96, 94, 105));
    return image;
}

class Test_IslandFinder : public UnitTest{
public:
    Test_IslandFinder()
        : UnitTest("AIPlaysAll::IslandFinder - the maps, the steps to them and the name")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        //  The maps.
        IslandWishes all;
        all.fill(true);
        auto passed = [](const IslandMapResult& map, IslandFactor factor){
            return map[factor].passed;
        };
        const IslandMapResult good = read_island_map(made_up_map(false, false, 261));
        const IslandVerdict verdict = judge_island(good, all);
        check(verdict.passed && verdict.score > 0.76,
            "the good island: " + tostr_fixed(verdict.score, 3) + ", " + describe_island(good, all));
        const IslandMapResult south = read_island_map(made_up_map(true, false, 261));
        check(!passed(south, IslandFactor::RIVER_MOUTHS), "two river mouths in the south");
        check(!judge_island(south, all).passed, "that island is not good");
        const IslandMapResult loose = read_island_map(made_up_map(false, true, 261));
        check(!passed(loose, IslandFactor::ROCKS), "loose rocks: " + loose[IslandFactor::ROCKS].summary);
        const IslandMapResult aside = read_island_map(made_up_map(false, false, 320));
        check(!passed(aside, IslandFactor::AIRPORT_PLAZA), "the airport is not below the plaza");
        IslandWishes no_airport = all;
        no_airport[(size_t)IslandFactor::AIRPORT_PLAZA] = false;
        check(judge_island(aside, no_airport).passed, "good for who does not mind the airport");
        const cv::Mat plain(344, 480, CV_8UC3, cv::Scalar(255, 255, 255));
        check(!judge_island(read_island_map(plain), IslandWishes{}).passed, "a white picture is no island");

        //  The four of them on the screen.
        cv::Mat page(1080, 1920, CV_8UC3, cv::Scalar(200, 225, 235));
        for (size_t c = 0; c < ISLAND_MAPS; c++){
            cv::Mat place = crop_island_map(page, c);
            cv::resize(made_up_map(c == 1, false, 261), place, place.size(), 0, 0, cv::INTER_AREA);
        }
        const IslandScreenResult maps = read_island_screen(page);
        check(maps.screen == IslandScreen::MAPS && maps.confidence > SURE,
            std::string("the four islands: ") + island_screen_name(maps.screen));
        check(island_maps_shown(page) >= MAPS_SHOWN, "the maps have their full colour");
        check(island_signature_change(island_maps_signature(page), island_maps_signature(page)) == 0, "they stand still");
        const cv::Mat black(360, 640, CV_8UC3, cv::Scalar(0, 0, 0));
        check(read_island_screen(black).screen == IslandScreen::NO_SIGNAL, "a black screen");

        //  The choice.
        const IslandVerdict yes{true, 0.9};
        const IslandVerdict no{false, 0.6};
        {
            IslandChoice choice(0.76, 3);
            using Answer = IslandChoice::Answer;
            check(choice.add({no, no, yes, no}) == Answer::LOOK_AGAIN, "once is not enough");
            check(choice.add({no, no, no, no}) == Answer::LOOK_AGAIN, "one miss does not throw it away");
            check(choice.add({no, no, yes, no}) == Answer::LOOK_AGAIN, "counted from the start again");
            check(choice.add({no, no, yes, no}) == Answer::LOOK_AGAIN, "twice");
            check(choice.add({no, no, yes, no}) == Answer::FOUND && choice.found() == 2, "three times");
        }
        {
            IslandChoice choice(0.76, 3);
            choice.add({no, no, no, no});
            choice.add({no, no, no, no});
            check(choice.add({no, no, no, no}) == IslandChoice::Answer::NONE_IS_GOOD, "three times none");
            IslandChoice strict(0.95, 1);
            check(strict.add({yes, no, no, no}) == IslandChoice::Answer::NONE_IS_GOOD, "the score is too low");
        }

        //  The steps.
        const cv::Mat a(54, 96, CV_8UC1, cv::Scalar(10));
        const cv::Mat b(54, 96, CV_8UC1, cv::Scalar(90));
        IslandFinderSteps steps;
        auto look = [&](IslandScreen screen, const cv::Mat& picture, double now){
            return steps.look({screen, 0.9}, picture, now).what;
        };
        steps.new_round(0);
        check(look(IslandScreen::DIALOGUE, a, 0) == IslandDo::WAIT, "a new screen is looked at twice");
        check(look(IslandScreen::DIALOGUE, a, 1) == IslandDo::PRESS_B, "talk goes on with B");
        check(look(IslandScreen::CHOICE, a, 2) == IslandDo::WAIT, "another screen");
        check(look(IslandScreen::CHOICE, a, 3) == IslandDo::PRESS_A, "a choice takes A");
        check(look(IslandScreen::NAME_KEYBOARD, a, 4) == IslandDo::WAIT, "the keyboard");
        check(look(IslandScreen::NAME_KEYBOARD, a, 5) == IslandDo::TYPE_NAME, "the name is typed");
        check(look(IslandScreen::NAME_KEYBOARD, a, 5.5) == IslandDo::WAIT, "not twice");
        check(look(IslandScreen::NAME_KEYBOARD, a, 8) == IslandDo::PRESS_PLUS, "only + again");
        check(look(IslandScreen::NAME_KEYBOARD, a, 12) == IslandDo::PRESS_PLUS, "and again");
        check(look(IslandScreen::NAME_KEYBOARD, a, 16) == IslandDo::PRESS_PLUS, "and again");
        check(look(IslandScreen::NAME_KEYBOARD, a, 20) == IslandDo::RESTART, "then it is stuck");
        steps.new_round(100);
        look(IslandScreen::MAPS, a, 100);
        check(look(IslandScreen::MAPS, a, 101) == IslandDo::READ_MAPS, "the four islands");
        steps.new_round(200);
        check(look(IslandScreen::UNKNOWN, a, 200) == IslandDo::WAIT, "an unknown screen");
        check(look(IslandScreen::UNKNOWN, a, 213) == IslandDo::RESTART, "for too long");
        steps.new_round(300);
        look(IslandScreen::DIALOGUE, a, 300);
        int presses = 0;
        double now = 301;
        while (presses < 100 && look(IslandScreen::DIALOGUE, a, now) == IslandDo::PRESS_B){
            presses++;
            now += 0.5;
        }
        check(presses == MAX_PRESSES, "presses that change nothing end: " + std::to_string(presses));
        steps.new_round(400);
        look(IslandScreen::DIALOGUE, a, 400);
        presses = 0;
        while (presses < 100 && look(IslandScreen::DIALOGUE, presses % 2 == 0 ? a : b, 401 + presses * 0.5) == IslandDo::PRESS_B){
            presses++;
        }
        check(presses == 100, "a talk that goes on is not stuck");

        //  The name.
        check(island_name_ok("Tom") && !island_name_ok("") && !island_name_ok("Tom 1") && !island_name_ok("Abcdefghijk"),
            "which names can be typed");
        KeySteps way = keyboard_steps('1', 'm');
        check(way.right == 6 && way.down == 3, "from 1 to m");
        way = keyboard_steps('p', 'a');
        check(way.right == -9 && way.down == 1, "from p to a");
        check(same_island_name(" T0m\n", "tom") && same_island_name("LiIy", "lily"), "letters that look alike");
        check(!same_island_name("Tim", "tom") && !same_island_name("", "tom"), "another name");
        cv::Mat keys(1080, 1920, CV_8UC3, cv::Scalar(240, 240, 240));
        check(lit_keyboard_key(keys) == 0, "no key is lit");
        //  "k": the eighth key of the third row.
        const cv::Point middle((int)((0.068 + 7 * 0.0757) * 1920), (int)((0.572 + 2 * 0.0785) * 1080));
        keys(cv::Rect(middle.x - 60, middle.y - 34, 120, 68)).setTo(cv::Scalar(180, 190, 60));
        check(lit_keyboard_key(keys) == 'k', "the k is lit");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_IslandFinder(UnitTestDatabase& database){
    database.add<Test_IslandFinder>();
}


}
}
