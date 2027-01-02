/*  Berry Blender
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <optional>
#include "Common/Cpp/Time.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/Images/ImageFilter.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "CommonTools/StartupChecks/StartProgramChecks.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_BerryPocketReader.h"
#include "VideoGames/PokemonRSE/Inference/PokemonRSE_BlenderDetector.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryRuntime.h"
#include "PokemonRSE_BerryBlender.h"
#include "PokemonRSE_BlenderTiming.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


BerryBlender_Descriptor::BerryBlender_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonRSE:BerryBlender",
        Pokemon::STRING_POKEMON + " RSE", "Berry Blender",
        "",
        "Blend berries in the order you choose, with an A at the right moment. (experimental)",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct BerryBlender_Descriptor::Stats : public StatsTracker{
    Stats()
        : blended(m_stats["Blended"])
        , best(m_stats["Best"])
        , good(m_stats["Good"])
        , misses(m_stats["Misses"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Blended");
        m_display_order.emplace_back("Best");
        m_display_order.emplace_back("Good");
        m_display_order.emplace_back("Misses");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& blended;
    std::atomic<uint64_t>& best;
    std::atomic<uint64_t>& good;
    std::atomic<uint64_t>& misses;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> BerryBlender_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


BerryBlender::BerryBlender()
    : HOW_TO(
        "<b>Before you start:</b> stand in front of a Berry Blender with people around it, facing it, with a "
        "Pokéblock Case that has room, and the berries in the bag. Your capture card should give 60 pictures a "
        "second.<br>The program takes the berries from the bag, presses A when the arrow is on your marker and "
        "answers the questions. In the first turns, when the arrow is slow, it learns the delay of your picture and "
        "controller. A blended berry is gone. Nothing is saved, not by the program and not by the game: save "
        "yourself afterwards.<br><br>"
        "Experimental: tested against a drawn game, not on a console yet. Not for the Japanese games."
    )
    , LANGUAGE(
        "<b>Game Language:</b><br>This is needed to read the berry name.",
        {Language::English, Language::French, Language::German, Language::Italian, Language::Spanish},
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , REPEAT(
        "<b>Start Over:</b><br>At the end of the list, go on with the first berry until none of them is left.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , DELAY(
        "<b>Delay (milliseconds):</b><br>From pressing A until it shows in the picture. "
        "The program learns this and writes it here for the next time.",
        LockMode::LOCK_WHILE_RUNNING,
        100, 0, 500
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(BERRIES);
    PA_ADD_OPTION(REPEAT);
    PA_ADD_OPTION(DELAY);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}



namespace{


using std::chrono::seconds;

double to_ms(WallClock::duration duration){
    return std::chrono::duration<double, std::milli>(duration).count();
}
std::string one_decimal(double value){
    char ret[32];
    snprintf(ret, sizeof(ret), "%.1f", value);
    return ret;
}


//  Watches the machine: where the arrow is, and what came of each press. The pressing itself is done by the program,
//  which asks here when.
class BlenderWatcher : public VisualInferenceCallback{
public:
    explicit BlenderWatcher(double delay)
        : VisualInferenceCallback("BlenderWatcher")
        , m_start(current_time())
        , m_delay(delay)
    {}

    enum class End{
        NONE,
        //  The ranking is there.
        DONE,
        //  The game does not answer to A.
        NO_ANSWER,
    };
    struct Result{
        End end = End::NONE;
        int best = 0;
        int good = 0;
        int misses = 0;
        //  The arrow was seen turning.
        bool turned = false;
        double top_speed = 0;
        double delay = 0;
        double uncertainty = 0;
    };
    Result result() const{
        std::lock_guard<std::mutex> lg(m_lock);
        Result ret = m_result;
        ret.delay = m_delay.milliseconds();
        ret.uncertainty = m_delay.uncertainty();
        return ret;
    }

    virtual void make_overlays(VideoOverlaySet& items) const override{
        const BoxOption& game = GameSettings::instance().GAME_BOX;
        items.add(COLOR_YELLOW, game.inner_to_outer(gba_box(72, 32, 96, 96)));
        items.add(COLOR_CYAN, game.inner_to_outer(gba_box(54, 14, 37, 37)));
        items.add(COLOR_CYAN, game.inner_to_outer(gba_box(149, 14, 37, 37)));
    }

    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override{
        const double time = to_ms(timestamp - m_start);
        if (time <= m_last_time){
            return false;
        }
        const double gap = time - m_last_time;
        m_last_time = time;

        const BlenderView view = read_blender_view(frame);
        if (view == BlenderView::TABLE){
            if (++m_tables >= 5){
                std::lock_guard<std::mutex> lg(m_lock);
                m_result.end = End::DONE;
                return true;
            }
            return false;
        }
        m_tables = 0;
        if (view != BlenderView::MACHINE){
            return false;
        }

        const std::optional<double> position = read_blender_arrow(frame);
        const BlenderMarker left = read_blender_marker(frame, BlenderSide::TOP_LEFT);
        const BlenderMarker right = read_blender_marker(frame, BlenderSide::TOP_RIGHT);

        std::lock_guard<std::mutex> lg(m_lock);
        if (position && !m_arrow.add(time, *position)){
            m_presses.reset();
            m_turning_since = -1;
        }
        if (!m_arrow.known()){
            m_turning_since = -1;
        }else if (m_turning_since < 0){
            m_turning_since = time;
        }

        //  Which marker is the player's. It is clear from when the arrow has landed.
        if (!m_side){
            if (m_turning_since < 0 || time - m_turning_since < STEADY_MS){
                return false;
            }
            if (left.red < MARKER_TAKEN && right.red < MARKER_TAKEN){
                return false;
            }
            m_side = left.red >= MARKER_TAKEN ? BlenderSide::TOP_LEFT : BlenderSide::TOP_RIGHT;
            m_result.turned = true;
        }
        if (!m_presses){
            m_presses.emplace(*m_side);
        }
        if (m_arrow.known()){
            m_result.top_speed = std::max(m_result.top_speed, m_arrow.turns_per_minute());
        }
        return read_answers(time, gap, position, *m_side == BlenderSide::TOP_LEFT ? left : right);
    }

    //  When to press next.
    std::optional<WallClock> next_press(WallClock now) const{
        std::lock_guard<std::mutex> lg(m_lock);
        if (!m_presses){
            return std::nullopt;
        }
        const std::optional<double> time = m_presses->next(m_arrow, m_delay, to_ms(now - m_start));
        if (!time){
            return std::nullopt;
        }
        return m_start + std::chrono::duration_cast<WallClock::duration>(std::chrono::duration<double, std::milli>(*time));
    }
    void pressed(WallClock at){
        std::lock_guard<std::mutex> lg(m_lock);
        const double time = to_ms(at - m_start);
        if (m_presses){
            m_presses->pressed(m_arrow, m_delay, time);
        }
        m_waiting.emplace_back(Answer{.pressed = time});
    }

private:
    struct Answer{
        double pressed;
        //  In the first picture with the answer. Negative: not seen yet.
        double seen = -1;
        double error = 0;
        double speed = 0;
        double gap = 0;
        bool yellow = false;
        bool blue = false;
    };

    bool read_answers(double time, double gap, const std::optional<double>& position, const BlenderMarker& marker){
        //  The marker as it is without an answer.
        const bool flash = marker.red < 0.5 * m_marker_red;
        if (!flash){
            m_marker_red = m_marker_red == 0 ? marker.red : m_marker_red + 0.1 * (marker.red - m_marker_red);
        }
        if (flash && !m_flash){
            for (Answer& answer : m_waiting){
                if (answer.seen >= 0 || time < answer.pressed + 5){
                    continue;
                }
                answer.seen = time;
                answer.gap = gap;
                answer.speed = m_arrow.known() ? m_arrow.speed() : 0;
                const double place = position ? *position : m_arrow.place_at(time);
                answer.error = blender_distance(place, blender_target(*m_side));
                m_unanswered = 0;
                break;
            }
        }
        m_flash = flash;

        for (Answer& answer : m_waiting){
            if (answer.seen >= 0){
                answer.yellow |= marker.yellow >= 0.04;
                answer.blue |= marker.blue >= 0.05;
            }
        }
        while (!m_waiting.empty()){
            const Answer& answer = m_waiting.front();
            if (answer.seen < 0){
                if (time - answer.pressed < ANSWER_MS){
                    break;
                }
                m_unanswered++;
            }else{
                if (time - answer.seen < SIGN_MS){
                    break;
                }
                const BlenderMark mark = answer.blue ? BlenderMark::MISS : answer.yellow ? BlenderMark::BEST : BlenderMark::GOOD;
                switch (mark){
                case BlenderMark::BEST: m_result.best++; break;
                case BlenderMark::GOOD: m_result.good++; break;
                case BlenderMark::MISS: m_result.misses++; break;
                }
                m_delay.learn(answer.error, answer.speed, mark, answer.gap);
            }
            m_waiting.pop_front();
        }
        if (m_unanswered >= 8){
            m_result.end = End::NO_ANSWER;
            return true;
        }
        return false;
    }

private:
    //  A marker with less of its red belongs to nobody.
    static constexpr double MARKER_TAKEN = 0.10;
    //  The arrow also turns while it falls in, for 730 milliseconds.
    static constexpr double STEADY_MS = 600;
    //  Nothing after this long: the game did not get the A.
    static constexpr double ANSWER_MS = 900;
    //  The target of a "Best" is yellow for the first time after four pictures, for four pictures.
    static constexpr double SIGN_MS = 140;

    const WallClock m_start;
    double m_last_time = -1000;
    int m_tables = 0;
    double m_turning_since = -1;
    double m_marker_red = 0;
    bool m_flash = false;
    int m_unanswered = 0;

    mutable std::mutex m_lock;
    BlenderArrow m_arrow;
    BlenderDelay m_delay;
    std::optional<BlenderSide> m_side;
    std::optional<BlenderPresses> m_presses;
    std::deque<Answer> m_waiting;
    Result m_result;
};


void press(ProControllerContext& context, Button button, Milliseconds release){
    pbf_press_button(context, button, 80ms, release);
    context.wait_for_all_requests();
}
void press(ProControllerContext& context, DpadPosition direction, Milliseconds release){
    pbf_press_dpad(context, direction, 80ms, release);
    context.wait_for_all_requests();
}


}   //  namespace



void BerryBlender::start_blender(SingleSwitchProgramEnvironment& env, ProControllerContext& context) const{
    env.log("Talking to the people at the blender.");
    const WallClock deadline = current_time() + seconds(120);
    WallClock last_words = current_time() - seconds(10);
    bool talked = false;
    int tries = 0;
    while (current_time() < deadline){
        VideoSnapshot frame = env.console.video().snapshot();
        if (!frame){
            context.wait_for(200ms);
            continue;
        }
        if (read_blender_view(*frame.frame) != BlenderView::NONE || bag_list_shown(*frame.frame)){
            return;
        }
        //  "Did you want to make some POKeBLOCKs?" and "Do you know how to make a POKeBLOCK?": the cursor is on YES.
        //  The program does not ask which game it is: green lines around the text in Emerald, blue ones in Ruby and Sapphire.
        if (words_shown(*frame.frame, StoryGame::EMERALD) || words_shown(*frame.frame, StoryGame::RUBY_SAPPHIRE)){
            last_words = current_time();
            talked = true;
            press(context, BUTTON_A, 520ms);
            continue;
        }
        if (current_time() - last_words < 4000ms){
            context.wait_for(100ms);
            continue;
        }
        if (++tries > 3){
            break;
        }
        press(context, BUTTON_A, 520ms);
        last_words = current_time() - 2000ms;
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        talked
            ? "The blender did not start. Are there berries in the bag, and is there room in the Pokéblock Case?"
            : "Nobody answered. Stand in front of the blender, facing it.",
        env.console
    );
}

bool BerryBlender::open_bag(SingleSwitchProgramEnvironment& env, ProControllerContext& context) const{
    const WallClock deadline = current_time() + seconds(60);
    WallClock last_seen = current_time();
    while (current_time() < deadline){
        VideoSnapshot frame = env.console.video().snapshot();
        if (!frame){
            context.wait_for(200ms);
            continue;
        }
        if (bag_list_shown(*frame.frame)){
            //  The list comes a moment after its paper.
            context.wait_for(700ms);
            return true;
        }
        const BlenderView view = read_blender_view(*frame.frame);
        if (view == BlenderView::MESSAGE){
            last_seen = current_time();
            press(context, BUTTON_A, 520ms);
            continue;
        }
        if (view != BlenderView::NONE){
            last_seen = current_time();
        }
        if (current_time() - last_seen > 7000ms){
            return false;
        }
        context.wait_for(100ms);
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "The bag did not open.",
        env.console
    );
}


BerryBlender::Stock BerryBlender::read_stock(SingleSwitchProgramEnvironment& env, ProControllerContext& context) const{
    env.log("Reading the berries in the bag...");
    //  To the top of the list. It opens where it was left.
    pbf_press_dpad(context, DPAD_UP, 4500ms, 500ms);
    context.wait_for_all_requests();

    Stock ret;
    std::string last_seen;
    for (int page = 0; page < 12; page++){
        VideoSnapshot frame = env.console.video().snapshot();
        if (!frame){
            context.wait_for(200ms);
            continue;
        }
        std::string last;
        bool end = false;
        for (int row = 0; row < BAG_LIST_ROWS; row++){
            const std::string berry = read_bag_berry(env.console, LANGUAGE, *frame.frame, row);
            if (hoenn_berry_number(berry) == 0){
                //  CLOSE BAG, or an empty row.
                end = row > 0 && !last.empty();
                continue;
            }
            end = false;
            last = berry;
            if (ret.find(berry) == ret.end()){
                ret[berry] = read_bag_quantity(*frame.frame, row);
            }
        }
        if (end || last == last_seen){
            break;
        }
        last_seen = last;
        for (int c = 0; c < BAG_LIST_ROWS - 1; c++){
            pbf_press_dpad(context, DPAD_DOWN, 80ms, 120ms);
        }
        pbf_wait(context, 300ms);
        context.wait_for_all_requests();
    }

    std::string text;
    for (const std::string& berry : hoenn_berries()){
        const auto iter = ret.find(berry);
        if (iter != ret.end()){
            text += (text.empty() ? "" : ", ") + berry + (iter->second < 0 ? "" : " x " + std::to_string(iter->second));
        }
    }
    env.log("In the bag: " + (text.empty() ? "no berry was read" : text) + ".", text.empty() ? COLOR_RED : COLOR_BLUE);
    return ret;
}

bool BerryBlender::choose_berry(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    const Stock& stock, const std::string& berry
) const{
    //  The bag sorts the berries by their number.
    const auto place_of = [&](const std::string& slug){
        int ret = 0;
        for (const auto& item : stock){
            if (item.first != slug && item.second != 0 && hoenn_berry_number(item.first) < hoenn_berry_number(slug)){
                ret++;
            }
        }
        return ret;
    };

    int not_read = 0;
    for (int tries = 0; tries < 12; tries++){
        VideoSnapshot frame = env.console.video().snapshot();
        const int cursor = frame ? bag_list_cursor(*frame.frame) : -1;
        const std::string now = cursor < 0 ? std::string() : read_bag_berry(env.console, LANGUAGE, *frame.frame, cursor);
        if (hoenn_berry_number(now) == 0){
            //  On CLOSE BAG, most likely.
            if (++not_read > 4){
                return false;
            }
            press(context, DPAD_UP, 400ms);
            continue;
        }
        if (now == berry){
            //  Its menu, then CONFIRM: the first in it in Emerald, and in Ruby and Sapphire the second, where the cursor
            //  is when the menu opens (item_menu.c, OnItemSelect_Field05()). One press may be missed.
            for (int c = 0; c < 8; c++){
                press(context, BUTTON_A, 700ms);
                frame = env.console.video().snapshot();
                if (frame && !bag_list_shown(*frame.frame)){
                    return true;
                }
            }
            return false;
        }
        const int steps = place_of(berry) - place_of(now);
        const bool down = hoenn_berry_number(berry) > hoenn_berry_number(now);
        for (int c = 0; c < std::max(std::abs(steps), 1); c++){
            pbf_press_dpad(context, down ? DPAD_DOWN : DPAD_UP, 80ms, 170ms);
        }
        pbf_wait(context, 300ms);
        context.wait_for_all_requests();
    }
    return false;
}



void BerryBlender::blend(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    BerryBlender_Descriptor::Stats& stats = env.current_stats<BerryBlender_Descriptor::Stats>();

    BlenderWatcher watcher(DELAY);
    context.wait_for_all_requests();
    run_until<ProControllerContext>(
        env.console, context,
        [&](ProControllerContext& pad){
            //  Berries that fly in, the arrow, a countdown: 15 seconds. The slowest blending takes some three minutes.
            const WallClock start = current_time();
            while (current_time() - start < seconds(watcher.result().turned ? 480 : 60)){
                const WallClock now = current_time();
                const std::optional<WallClock> at = watcher.next_press(now);
                const double wait = at ? to_ms(*at - now) : 1000;
                if (wait > 25){
                    pad.wait_for(Milliseconds(std::clamp(static_cast<int>(wait) - 20, 1, 8)));
                    continue;
                }
                //  The rest of the wait goes to the controller together with the press: it keeps time better.
                const Milliseconds rest(std::max(static_cast<int>(std::lround(wait)), 0));
                watcher.pressed(now + rest);
                if (rest > 0ms){
                    pbf_wait(pad, rest);
                }
                pbf_press_button(pad, BUTTON_A, 50ms, 40ms);
                pad.wait_for_all_requests();
            }
        },
        {{watcher, 8ms}}
    );

    const BlenderWatcher::Result result = watcher.result();
    if (result.end != BlenderWatcher::End::DONE){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            result.end == BlenderWatcher::End::NO_ANSWER
                ? "The blender does not answer to A: the marker did not flash."
                : result.turned
                ? "The blending did not end."
                : "The arrow of the blender was not seen turning. Does the capture card give a clear picture of the game?",
            env.console
        );
    }
    stats.blended++;
    stats.best += result.best;
    stats.good += result.good;
    stats.misses += result.misses;
    env.update_stats();
    env.log(
        "Blended: " + std::to_string(result.best) + " Best, " + std::to_string(result.good) + " Good, "
        + std::to_string(result.misses) + " Miss. About " + one_decimal(result.top_speed)
        + " RPM. The delay is " + std::to_string(std::lround(result.delay)) + " ms (give or take "
        + std::to_string(std::max(std::lround(result.uncertainty), 1l)) + ").",
        COLOR_BLUE
    );
    DELAY.set(static_cast<uint16_t>(std::lround(std::min(result.delay, 500.))));
}


void BerryBlender::finish_blending(SingleSwitchProgramEnvironment& env, ProControllerContext& context, bool again) const{
    //  The tables want an A. At the texts and at the question B does the same as A, but for the question: it is NO.
    const WallClock deadline = current_time() + seconds(120);
    bool block_read = false;
    bool answered = false;
    std::optional<WallClock> gone;
    while (current_time() < deadline){
        VideoSnapshot frame = env.console.video().snapshot();
        if (!frame){
            context.wait_for(200ms);
            continue;
        }
        const BlenderView view = read_blender_view(*frame.frame);
        if (answered && view != BlenderView::QUESTION){
            return;
        }
        if (view != BlenderView::NONE){
            gone.reset();
        }else if (!gone){
            gone = current_time();
        }else if (block_read && current_time() - *gone > 800ms){
            //  With a very late picture the last A or B already answered the question.
            env.log("The question went by unseen.", COLOR_ORANGE);
            return;
        }else if (current_time() - *gone > 10000ms){
            break;
        }
        switch (view){
        case BlenderView::TABLE:
            press(context, BUTTON_A, 520ms);
            break;
        case BlenderView::MESSAGE:
            if (!block_read){
                //  "RED POKeBLOCK was made! The level is 24, and the feel is 20."
                block_read = true;
                context.wait_for(2500ms);
                frame = env.console.video().snapshot();
                if (!frame){
                    break;
                }
                std::string text = OCR::ocr_read(
                    LANGUAGE,
                    to_blackwhite_rgb32_range(
                        extract_box_reference(
                            *frame.frame, GameSettings::instance().GAME_BOX.inner_to_outer(gba_box(12, 118, 216, 36))
                        ),
                        true, combine_rgb(0, 0, 0), combine_rgb(150, 150, 150)
                    ),
                    OCR::PageSegMode::SINGLE_BLOCK
                );
                std::replace(text.begin(), text.end(), '\n', ' ');
                env.log("The game says: " + text);
            }
            press(context, again ? BUTTON_A : BUTTON_B, 420ms);
            break;
        case BlenderView::QUESTION:
            context.wait_for(200ms);
            press(context, again ? BUTTON_A : BUTTON_B, 420ms);
            answered = true;
            break;
        case BlenderView::MACHINE:
        case BlenderView::NONE:
            context.wait_for(100ms);
            break;
        }
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "The question whether to blend another berry did not come.",
        env.console
    );
}



void BerryBlender::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    StartProgramChecks::check_performance_class_wired_or_wireless(context);
    BerryBlender_Descriptor::Stats& stats = env.current_stats<BerryBlender_Descriptor::Stats>();

    const std::vector<std::string> wanted = BERRIES.berries();
    if (wanted.empty()){
        throw UserSetupError(env.console, "Put at least one berry in the list.");
    }

    Stock stock;
    bool stock_read = false;
    size_t next = 0;
    //  The next entry of the list that the bag still has. SIZE_MAX: none.
    const auto next_berry = [&]{
        for (size_t c = 0; c < wanted.size(); c++){
            const size_t index = next + c;
            if (index >= wanted.size() && !REPEAT){
                break;
            }
            const auto iter = stock.find(wanted[index % wanted.size()]);
            if (iter != stock.end() && iter->second != 0){
                return index % wanted.size();
            }
        }
        return SIZE_MAX;
    };

    try{
        start_blender(env, context);
        while (true){
            if (!open_bag(env, context)){
                env.log("The blending is over: no berries left, or the Pokéblock Case is full.", COLOR_ORANGE);
                break;
            }
            if (!stock_read){
                stock = read_stock(env, context);
                stock_read = true;
                for (const std::string& berry : wanted){
                    if (stock.find(berry) == stock.end()){
                        env.log("Not in the bag: " + berry + ".", COLOR_ORANGE);
                        stock[berry] = 0;
                    }
                }
            }

            //  The game does not close the bag here before a berry is chosen.
            while (true){
                const size_t index = next_berry();
                if (index == SIZE_MAX){
                    OperationFailedExceptionWithScreenshot::fire(
                        ErrorReportMode::NO_ERROR_REPORT,
                        "None of the berries of the list is in the bag. The game waits for one: choose it yourself, or reset.",
                        env.console
                    );
                }
                const std::string berry = wanted[index];
                next = index + 1;
                if (choose_berry(env, context, stock, berry)){
                    env.log("Blending: " + berry + ".", COLOR_BLUE);
                    if (stock[berry] > 0){
                        stock[berry]--;
                    }
                    break;
                }
                env.log("Not found in the bag: " + berry + ".", COLOR_ORANGE);
                stock[berry] = 0;
            }

            blend(env, context);
            const bool again = next_berry() != SIZE_MAX;
            finish_blending(env, context, again);
            send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);
            if (!again){
                break;
            }
        }
    }catch (OperationFailedException&){
        stats.errors++;
        env.update_stats();
        throw;
    }

    //  Until the player stands in front of the blender again.
    context.wait_for(3000ms);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



}
}
}
