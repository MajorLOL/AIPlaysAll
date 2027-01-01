/*  BDSP AutoStory - Walk
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  BattleDialogWatcher adapted from PokemonAutomation/Arduino-Source#1717 by
 *  Developer-Butters.
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <string_view>
#include <utility>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTools/ImageDiff.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "Pokemon/Navigation/Grid/Maps/Pokemon_MoveMechanics.h"
#include "PokemonBDSP/Inference/PokemonBDSP_DialogDetector.h"
#include "PokemonBDSP/Inference/PokemonBDSP_TransitionWatchers.h"
#include "PokemonBDSP/Inference/Battles/PokemonBDSP_BattleMenuDetector.h"
#include "PokemonBDSP_AutoStoryIndoors.h"
#include "PokemonBDSP_AutoStoryLocation.h"
#include "PokemonBDSP_AutoStoryLocationBannerWatcher.h"
#include "PokemonBDSP_AutoStoryWalk.h"
#include "PokemonBDSP_AutoStoryWalkDpad.h"
#include "PokemonBDSP_AutoStoryWalkProbe.h"
#include "PokemonBDSP_AutoStoryWalkResult.h"
#include "PokemonBDSP_AutoStoryWalkScreen.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace std::chrono_literals;


std::string walk_stop_name(WalkStop stop){
    switch (stop){
    case WalkStop::ARRIVED:     return "arrived";
    case WalkStop::DIALOG:      return "dialog";
    case WalkStop::TRANSITION:  return "transition";
    case WalkStop::BLOCKED:     return "blocked";
    case WalkStop::LIMIT:       return "limit";
    }
    return "?";
}


double walk_screen_change(const ImageViewRGB32& before, const ImageViewRGB32& after){
    //  Small copies: only the whole-view scroll matters, not detail.
    return ImageMatch::pixel_RMSD(before.scale_to(192, 108), after.scale_to(192, 108));
}

Pokemon::SceneChange walk_scenes_differ(const Pokemon::TransitionSample& before, const Pokemon::TransitionSample& after){
    if (!before.frame || !after.frame){
        return Pokemon::SceneChange::UNKNOWN;
    }
    return walk_screen_change(*before.frame.frame, *after.frame.frame) > WALK_SCENE_CHANGE
        ? Pokemon::SceneChange::DIFFERENT
        : Pokemon::SceneChange::SAME;
}


namespace{

//  Keeps when `on` began: set on its first frame, cleared on a frame without.
void hold_since(std::optional<WallClock>& since, bool on, WallClock time){
    if (!on){
        since.reset();
    }else if (!since){
        since = time;
    }
}

} // namespace

WarpFadeWatch::WarpFadeWatch(WarpFadeRule rule, Pokemon::TransitionTracker::CompareScenes compare)
    : m_rule(rule)
    , m_tracker(Pokemon::BDSP_FADE_PROFILE, std::move(compare))
{}

WarpFade WarpFadeWatch::push(const Pokemon::TransitionSample& sample){
    const Pokemon::FadeProfile& profile = Pokemon::BDSP_FADE_PROFILE;
    const std::optional<Pokemon::Transition> done = m_tracker.push(sample);
    const double stddev = sample.middle.stddev.sum();
    const double sum = sample.middle.average.sum();
    const double dark_stddev = m_rule.partial_dark ? profile.partial_max_stddev_sum : profile.uniform_max_stddev_sum;
    const bool dark = stddev <= dark_stddev && sum <= profile.dark_max_sum;
    const bool white = stddev <= profile.uniform_max_stddev_sum && sum >= profile.white_min_sum;
    if (dark && !m_dark_since){
        m_went_dark = sample.time;
    }
    hold_since(m_dark_since, dark, sample.time);
    hold_since(m_white_since, white, sample.time);
    if (m_dark_since && sample.time - *m_dark_since >= m_rule.dark_for){
        m_how = "dark";
        return WarpFade::BLACK;
    }
    if (m_white_since && sample.time - *m_white_since >= m_rule.white_for){
        m_how = "white";
        return WarpFade::WHITE;
    }
    //  Too short for the rule, or its hold unseen: the scene after decides.
    if (!done || done->change != Pokemon::SceneChange::DIFFERENT || done->kind == Pokemon::TransitionKind::FLASH){
        return WarpFade::NONE;
    }
    m_how = describe(*done, done->start);
    return done->kind == Pokemon::TransitionKind::FADE_BLACK ? WarpFade::BLACK : WarpFade::WHITE;
}


namespace detail{
namespace{

constexpr int VIEW_WIDTH = 192;
constexpr int VIEW_HEIGHT = 108;
//  A horizontal step scrolls 12 to 17 pixels of the 192x108 copy across
//  perspective bands (lab-B 2026-11-21, 00.03 into_dawns_scene west 7 open:
//  12-14 top, 15-17 bottom; reach 12 clamped near bands and read steps as
//  still). Vertical steps scroll 2 to 10 pixels.
constexpr int VIEW_REACH_X = 18;
constexpr int VIEW_REACH_Y = 12;

//  The mean of the pixel at (x, y) and its neighbours, each colour channel.
uint32_t neighbourhood_mean(const ImageRGB32& image, int x, int y){
    const int width = (int)image.width();
    const int height = (int)image.height();
    uint32_t sums[3] = {0, 0, 0};
    uint32_t count = 0;
    for (int ny = std::max(y - 1, 0); ny <= std::min(y + 1, height - 1); ny++){
        for (int nx = std::max(x - 1, 0); nx <= std::min(x + 1, width - 1); nx++){
            const uint32_t p = image.pixel(nx, ny);
            sums[0] += p & 0xff;
            sums[1] += (p >> 8) & 0xff;
            sums[2] += (p >> 16) & 0xff;
            count++;
        }
    }
    return 0xff000000 | (sums[2] / count) << 16 | (sums[1] / count) << 8 | sums[0] / count;
}

//  Each pixel's 3x3 neighbourhood mean. The copy samples the frame every 10
//  pixels, so grass and roof tiles alias, and a scroll that is not a whole
//  pixel of the copy, as the far rows' are, lines up only partly.
ImageRGB32 smoothed(const ImageRGB32& image){
    ImageRGB32 out(image.width(), image.height());
    for (int y = 0; y < (int)image.height(); y++){
        for (int x = 0; x < (int)image.width(); x++){
            out.pixel(x, y) = neighbourhood_mean(image, x, y);
        }
    }
    return out;
}

//  The player's box, which moves with the camera, not with the scenery.
bool in_player_box(int x, int y){
    return x >= VIEW_WIDTH * 42 / 100 && x < VIEW_WIDTH * 58 / 100
        && y >= VIEW_HEIGHT * 30 / 100 && y < VIEW_HEIGHT * 75 / 100;
}

//  Mean difference per colour channel between `after` and `before` shifted
//  by (dx, dy), over the rows [top, bottom) outside the player's box.
double band_difference(const ImageRGB32& before, const ImageRGB32& after, int top, int bottom, int dx, int dy){
    uint64_t sum = 0;
    size_t count = 0;
    for (int y = top; y < bottom; y++){
        for (int x = VIEW_REACH_X; x < VIEW_WIDTH - VIEW_REACH_X; x++){
            if (in_player_box(x, y)){
                continue;
            }
            const uint32_t p = before.pixel(x - dx, y - dy);
            const uint32_t q = after.pixel(x, y);
            for (int shift = 0; shift < 24; shift += 8){
                const int c = (int)((p >> shift) & 0xff) - (int)((q >> shift) & 0xff);
                sum += c < 0 ? -c : c;
            }
            count += 3;
        }
    }
    return count == 0 ? 0 : (double)sum / (double)count;
}

BandShift band_shift(const ImageRGB32& before, const ImageRGB32& after, int top, int bottom){
    BandShift best;
    best.unshifted = band_difference(before, after, top, bottom, 0, 0);
    best.shifted = best.unshifted;
    for (int dy = -VIEW_REACH_Y; dy <= VIEW_REACH_Y; dy++){
        for (int dx = -VIEW_REACH_X; dx <= VIEW_REACH_X; dx++){
            if (dx == 0 && dy == 0){
                continue;
            }
            const double d = band_difference(before, after, top, bottom, dx, dy);
            if (d < best.shifted){
                best.shifted = d;
                best.dx = dx;
                best.dy = dy;
            }
        }
    }
    return best;
}

int sign(int value){
    return (value > 0) - (value < 0);
}

//  The way a band scrolled: the sign of its larger component, both for a
//  diagonal. Bands of one step differ by a pixel or two across.
std::pair<int, int> scroll_way(const BandShift& band){
    const int across = std::abs(band.dx);
    const int down = std::abs(band.dy);
    return {across >= down ? sign(band.dx) : 0, down >= across ? sign(band.dy) : 0};
}

} // namespace

bool BandShift::lines_up() const{
    constexpr double LEAST_DIFFERENCE = 3;  //  standing still in the video: 0 to 1.5
    return (dx != 0 || dy != 0) && unshifted >= LEAST_DIFFERENCE && unshifted >= 2 * shifted;
}

bool ViewShift::scrolled() const{
    constexpr double ACTIVE_DIFFERENCE = 3;
    const size_t active = (size_t)std::count_if(bands.begin(), bands.end(), [](const BandShift& band){
        return band.unshifted >= ACTIVE_DIFFERENCE;
    });
    //  Usually >= 3 bands must line up (>= 2x). At a cave's edge (01.03 Oreburgh
    //  Mine B1F), half the view is black void -> accept 2 of 2 active bands. In
    //  a narrow vertical cave corridor, perspective drops the far 2 bands to
    //  ~1.8x -> accept >= 2 strong bands when all 4 bands agree at >= 1.5x.
    const size_t needed = active == 2 ? 2 : 3;
    for (const BandShift& band : bands){
        if (!band.lines_up()){
            continue;
        }
        const auto way = scroll_way(band);
        const size_t agreeing = (size_t)std::count_if(bands.begin(), bands.end(), [&](const BandShift& other){
            return other.lines_up() && scroll_way(other) == way;
        });
        if (agreeing >= needed){
            return true;
        }
        const size_t leaning = (size_t)std::count_if(bands.begin(), bands.end(), [&](const BandShift& other){
            return (other.dx != 0 || other.dy != 0) && other.unshifted >= ACTIVE_DIFFERENCE &&
                other.unshifted >= 1.5 * other.shifted && scroll_way(other) == way;
        });
        if (agreeing >= 2 && leaning == BANDS){
            return true;
        }
    }
    return false;
}

ViewShift walk_view_shift(const ImageViewRGB32& before, const ImageViewRGB32& after){
    const ImageRGB32 a = smoothed(before.scale_to(VIEW_WIDTH, VIEW_HEIGHT));
    const ImageRGB32 b = smoothed(after.scale_to(VIEW_WIDTH, VIEW_HEIGHT));
    constexpr int ROWS = VIEW_HEIGHT - 2 * VIEW_REACH_Y;
    constexpr int BANDS = (int)ViewShift::BANDS;
    ViewShift shift;
    for (int i = 0; i < BANDS; i++){
        shift.bands[i] = band_shift(a, b, VIEW_REACH_Y + ROWS * i / BANDS, VIEW_REACH_Y + ROWS * (i + 1) / BANDS);
    }
    return shift;
}

std::string describe_view_shift(const ViewShift& shift){
    std::string text;
    for (const BandShift& band : shift.bands){
        const std::string ratio = band.shifted > 0 ? std::format("{:.2f}", band.unshifted / band.shifted) : "inf";
        text += std::format("{}({}, {}) {:.1f}/{:.1f}={}", text.empty() ? "" : ", ",
            band.dx, band.dy, band.unshifted, band.shifted, ratio);
    }
    return text;
}

bool PixelChangeCoverage::scrolled() const{
    return changed_rows >= 0.45 && changed_cols >= 0.45;
}

PixelChangeCoverage walk_pixel_coverage(const ImageViewRGB32& before, const ImageViewRGB32& after){
    const ImageRGB32 a = before.scale_to(VIEW_WIDTH, VIEW_HEIGHT);
    const ImageRGB32 b = after.scale_to(VIEW_WIDTH, VIEW_HEIGHT);
    constexpr int PIXEL_SUM_DELTA = 36, VOID_RGB_SUM = 45;
    std::array<int, VIEW_WIDTH> col_hits{}, col_lit{};
    int changed_rows = 0, lit_rows = 0;
    size_t changed_pixels = 0, lit_pixels = 0;
    for (int y = 0; y < VIEW_HEIGHT; y++){
        int row_hits = 0, row_lit = 0;
        for (int x = 0; x < VIEW_WIDTH; x++){
            const Color p(a.pixel(x, y)), q(b.pixel(x, y));
            if (p.red() + p.green() + p.blue() < VOID_RGB_SUM && q.red() + q.green() + q.blue() < VOID_RGB_SUM){
                continue;
            }
            lit_pixels++; row_lit++; col_lit[(size_t)x]++;
            const int d = std::abs((int)p.red() - (int)q.red()) + std::abs((int)p.green() - (int)q.green()) + std::abs((int)p.blue() - (int)q.blue());
            if (d > PIXEL_SUM_DELTA){
                changed_pixels++; row_hits++; col_hits[(size_t)x]++;
            }
        }
        lit_rows += row_lit >= VIEW_WIDTH / 4 ? 1 : 0;
        changed_rows += row_lit >= VIEW_WIDTH / 4 && row_hits * 4 >= row_lit ? 1 : 0;
    }
    int changed_cols = 0, lit_cols = 0;
    for (size_t x = 0; x < VIEW_WIDTH; x++){
        lit_cols += col_lit[x] >= VIEW_HEIGHT / 8 ? 1 : 0;
        changed_cols += col_lit[x] >= VIEW_HEIGHT / 8 && col_hits[x] * 4 >= col_lit[x] ? 1 : 0;
    }
    return {lit_rows > 0 ? (double)changed_rows / lit_rows : 0.0, lit_cols > 0 ? (double)changed_cols / lit_cols : 0.0,
        lit_pixels > 0 ? (double)changed_pixels / lit_pixels : 0.0};
}

bool tap_moved(const ImageViewRGB32& before, const ImageViewRGB32& after, double line){
    return read_tap(before, after, line).moved;
}

TapRead read_tap(const ImageViewRGB32& before, const ImageViewRGB32& after, double line){
    TapRead read;
    if (indoors(after)){
        read.moved = walk_screen_change(before, after) >= line;
        return read;
    }
    read.shift = walk_view_shift(before, after);
    read.moved = read.shift->scrolled();
    return read;
}

StillTapFrames::StillTapFrames(Save save, size_t max_pairs)
    : m_save(std::move(save))
    , m_max_pairs(max_pairs)
{}

void StillTapFrames::keep_if_suspect(const TapChunk& tap, const ImageViewRGB32& before, const ImageViewRGB32& after){
    constexpr double NEAR_A_STEP = 0.6;
    if (tap.moved || tap.change < NEAR_A_STEP * tap.largest || m_saved >= m_max_pairs || !m_save){
        return;
    }
    m_saved++;
    m_save(before, after, tap.chunk);
}
} // namespace detail


namespace{

//  The battle's text box, held for 250ms.
class BattleDialogWatcher : public DetectorToFinder<BattleDialogDetector>{
public:
    explicit BattleDialogWatcher(Color color)
        : DetectorToFinder("BattleDialogWatcher", std::chrono::milliseconds(250), color)
    {}
};

VideoSnapshot snapshot_or_fail(VideoStream& stream, const std::string& label){
    VideoSnapshot frame = stream.video().snapshot();
    if (!frame){
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::SEND_ERROR_REPORT,
            label + ": No video frame.", stream);
    }
    return frame;
}

//  A stick straight north, south, east or west goes on the D-pad: the D-pad
//  moves whole tiles, the stick stops between them (on the console a 100 ms
//  stick tap moved ~0.6 tile; r57 to r61 walked a column off after stick
//  holds). Diagonals stay on the stick.
bool straight(JoystickPosition stick){
    return (stick.x == 0) != (stick.y == 0);
}
DpadPosition dpad_toward(JoystickPosition stick){
    return stick.x < 0 ? DPAD_LEFT : stick.x > 0 ? DPAD_RIGHT : stick.y > 0 ? DPAD_UP : DPAD_DOWN;
}

//  After a white or black flash: an encounter's, if its battle shows; else a
//  door or cave exit's fade (#268 slice 3; cave wild battle intro after black
//  flash took ~6 s before BattleDialogWatcher on lab-B, 2026-11-21 04:11).
constexpr Milliseconds FLASH_BATTLE_WAIT = 8000ms;

//  After a black screen: a battle if a battle screen shows up, else a transition.
bool black_screen_was_battle(VideoStream& stream, ProControllerContext& context){
    BattleMenuWatcher battle_menu(BattleType::STARTER, COLOR_YELLOW);
    BattleDialogWatcher battle_dialog(COLOR_YELLOW);
    BlackScreenWatcher gone(COLOR_RED, {0.1, 0.1, 0.8, 0.8}, Pokemon::BDSP_FADE_PROFILE.dark_max_sum, Pokemon::BDSP_FADE_PROFILE.uniform_max_stddev_sum,
        BlackScreenWatcher::FinderType::GONE, 500ms);
    const int ret = wait_until(stream, context, 10s, {{battle_menu}, {battle_dialog}, {gone}});
    if (ret == 2){
        //  The battle intro also starts from black; give its first screen time.
        BattleMenuWatcher late_menu(BattleType::STARTER, COLOR_YELLOW);
        BattleDialogWatcher late_dialog(COLOR_YELLOW);
        return wait_until(stream, context, FLASH_BATTLE_WAIT, {{late_menu}, {late_dialog}}) >= 0;
    }
    return ret >= 0;
}

//  A grass encounter opens with a leaf animation, neither white nor black, and
//  shows the battle's text box a few seconds later. After a change of the
//  whole screen that walking cannot make, wait for the battle to show.
bool battle_follows(VideoStream& stream, ProControllerContext& context, Milliseconds wait = 5000ms){
    BattleMenuWatcher battle_menu(BattleType::STARTER, COLOR_YELLOW);
    BattleDialogWatcher battle_dialog(COLOR_YELLOW);
    return wait_until(stream, context, wait, {{battle_menu}, {battle_dialog}}) >= 0;
}

//  Records that the screen shows `events` now, in `log` if there is one.
void record_now(ScreenEventLog* log, const ScreenEvents& events){
    if (log != nullptr){
        log->record(events, current_time());
    }
}

//  What the late watch's watcher `ret` saw: 0 the encounter flash, 1 black,
//  2 the battle menu, 3 the battle's text box.
ScreenEvents late_watch_events(int ret){
    switch (ret){
    case 0:
        return {ScreenEvent::FADE_WHITE};
    case 1:
        return {ScreenEvent::FADE_BLACK};
    case 2:
    case 3:
        return {ScreenEvent::BATTLE_STARTED};
    default:
        return {};
    }
}

} // namespace

//  A step in tall grass that was started before the stick was released still
//  finishes, and its encounter starts after the walk has ended. Watch a little
//  longer, and run from it. Returns whether there was one.
bool run_from_late_encounter(
    VideoStream& stream, ProControllerContext& context, const WildBattleEscape& escape, const std::string& label,
    ScreenEventLog* events
){
    VideoSnapshot before = stream.video().snapshot();
    WhiteScreenOverWatcher encounter_flash(COLOR_YELLOW, {0.1, 0.1, 0.8, 0.8});
    BlackScreenWatcher black(COLOR_RED);
    BattleMenuWatcher battle_menu(BattleType::STANDARD, COLOR_YELLOW);
    BattleDialogWatcher battle_dialog(COLOR_YELLOW);
    const int ret = wait_until(stream, context, 1200ms, {{encounter_flash}, {black}, {battle_menu}, {battle_dialog}});
    record_now(events, late_watch_events(ret));
    bool battle = ret == 0 || ret == 2 || ret == 3 || (ret == 1 && black_screen_was_battle(stream, context));
    if (ret < 0){
        VideoSnapshot after = stream.video().snapshot();
        battle = before && after && walk_screen_change(*before.frame, *after.frame) > WALK_SCENE_CHANGE &&
            battle_follows(stream, context);
    }
    if (!battle){
        return false;
    }
    record_now(events, {ScreenEvent::BATTLE_STARTED});
    stream.log("[Walk] " + label + ": wild battle after the walk; running.");
    escape(stream, context);
    context.wait_for_all_requests();
    record_now(events, {});
    return true;
}
namespace{

//  Samples the screen every 100ms for probe_walk() and stops it once the view
//  has been still for 800ms.
class WalkProbeSampler : public VisualInferenceCallback{
public:
    WalkProbeSampler(WalkProbe& result, double moving_change, WallClock start)
        : VisualInferenceCallback("WalkProbeSampler")
        , m_result(result)
        , m_moving_change(moving_change)
        , m_start(start)
    {}
    virtual void make_overlays(VideoOverlaySet&) const override{}
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override{
        if (m_has_last && timestamp - m_last_time < 100ms){
            return false;
        }
        const Milliseconds at = std::chrono::duration_cast<Milliseconds>(timestamp - m_start);
        ImageRGB32 scaled = frame.scale_to(192, 108);
        if (m_has_last){
            const double change = ImageMatch::pixel_RMSD(m_last, scaled);
            m_result.samples.push_back({at, change});
            if (change >= m_moving_change){
                if (m_result.first_move < 0ms){
                    m_result.first_move = at;
                }
                m_result.last_move = at;
            }
        }
        m_last = std::move(scaled);
        m_last_time = timestamp;
        m_has_last = true;
        const Milliseconds still_since = m_result.last_move < 0ms ? 0ms : m_result.last_move;
        return at - still_since >= 800ms;
    }

private:
    WalkProbe& m_result;
    double m_moving_change;
    WallClock m_start;
    ImageRGB32 m_last;
    WallClock m_last_time;
    bool m_has_last = false;
};

//  What a walk presses.
enum class WalkInput{ STICK, DPAD, DPAD_RUN, TAPS };
//  What a battle that starts on the way is.
enum class WildPolicy{ RUN_FROM, STOP_AT };

struct WalkSpec{
    JoystickPosition stick;
    Milliseconds limit = 0ms;
    std::string label;
    WalkArrived arrived = nullptr;
    WalkInput input = WalkInput::STICK;
    WildPolicy wild = WildPolicy::RUN_FROM;
};

WarpFade uniform_fade(const ImageViewRGB32& frame){
    const ImageStats middle = image_stats(extract_box_reference(frame, ImageFloatBox(0.1, 0.1, 0.8, 0.8)));
    const Pokemon::FadeProfile& profile = Pokemon::BDSP_FADE_PROFILE;
    if (middle.stddev.sum() > profile.uniform_max_stddev_sum){
        return WarpFade::NONE;
    }
    return middle.average.sum() >= profile.white_min_sum ? WarpFade::WHITE
        : middle.average.sum() <= profile.dark_max_sum ? WarpFade::BLACK : WarpFade::NONE;
}

enum class ChunkNext{ STOP, NEXT_CHUNK, LOOK };
struct ChunkVerdict{
    ChunkNext next = ChunkNext::LOOK;
    WalkStop stop = WalkStop::LIMIT;
};

//  walk_until() and its variants: holds the input a chunk at a time, and
//  after each chunk reads the watchers, then the screen.
class WalkUntil{
public:
    WalkUntil(VideoStream& stream, ProControllerContext& context, const WildBattleEscape& escape, const WalkSpec& spec)
        : m_stream(stream)
        , m_context(context)
        , m_escape(escape)
        , m_spec(spec)
        , m_dpad(spec.stick.x < 0 ? DPAD_LEFT : spec.stick.x > 0 ? DPAD_RIGHT : spec.stick.y > 0 ? DPAD_UP : DPAD_DOWN)
    {}

    WalkResult run(){
        //  A tile a tap: the step tap held, the rest released, so each chunk is one tile.
        const Pokemon::StepTap& tap = Pokemon::BDSP_MOVE_MECHANICS.walk.tap;
        const Milliseconds CHUNK = m_spec.input == WalkInput::TAPS ? tap.hold + tap.release : 400ms;
        m_context.wait_for_all_requests();
        m_result.started = current_time();
        m_result.events.record({}, m_result.started);
        m_before = snapshot_or_fail(m_stream, m_spec.label);
        while (true){
            if (m_spec.arrived && m_spec.arrived(*m_before.frame)){
                return finish(WalkStop::ARRIVED);
            }
            if (m_result.walked >= m_spec.limit){
                return finish(WalkStop::LIMIT);
            }
            const Milliseconds chunk = std::min(CHUNK, m_spec.limit - m_result.walked);
            const int ret = hold(chunk);
            m_chunks++;
            m_result.walked += chunk;
            ChunkVerdict verdict = after_watchers(ret);
            if (verdict.next == ChunkNext::LOOK){
                verdict = look();
            }
            if (verdict.next == ChunkNext::STOP){
                return finish(verdict.stop);
            }
        }
    }

private:
    //  The banner watcher only looks (m_banner keeps the first read); a
    //  fade ends the chunk: dark (fade_of()'s uniform test, a cave's dim
    //  fade too) or the white of an encounter or a cave exit.
    int hold(Milliseconds chunk){
        WhiteScreenOverWatcher encounter_flash(COLOR_YELLOW, {0.1, 0.1, 0.8, 0.8});
        BlackScreenWatcher black(COLOR_RED, {0.1, 0.1, 0.8, 0.8}, Pokemon::BDSP_FADE_PROFILE.dark_max_sum, Pokemon::BDSP_FADE_PROFILE.uniform_max_stddev_sum);
        BattleMenuWatcher battle_menu(BattleType::STANDARD, COLOR_YELLOW);
        ShortDialogWatcher dialog(COLOR_YELLOW);
        BattleDialogWatcher battle_dialog(COLOR_YELLOW);
        const int ret = run_until<ProControllerContext>(
            m_stream, m_context,
            [&](ProControllerContext& context){
                press(context, chunk);
            },
            {{encounter_flash}, {black}, {battle_menu}, {dialog}, {battle_dialog}, {m_banner}}
        );
        m_result.warp.banner = m_banner.seen();
        return ret;
    }

    void press(ProControllerContext& context, Milliseconds chunk) const{
        switch (m_spec.input){
        case WalkInput::TAPS:{
            const Pokemon::StepTap& tap = Pokemon::BDSP_MOVE_MECHANICS.walk.tap;
            pbf_press_dpad(context, m_dpad, tap.hold, chunk - tap.hold);
            return;
        }
        case WalkInput::DPAD_RUN:
            ssf_press_button(context, BUTTON_B, 0ms, chunk, 0ms);
            ssf_press_dpad(context, m_dpad, chunk, chunk, 0ms);
            return;
        case WalkInput::DPAD:
            pbf_press_dpad(context, m_dpad, chunk, 0ms);
            return;
        case WalkInput::STICK:
            pbf_move_left_joystick(context, m_spec.stick, chunk, 0ms);
            return;
        }
    }

    //  The watchers: 0 the encounter flash, 1 black, 2 the battle menu, 3 a
    //  dialogue, 4 the battle's text box.
    ChunkVerdict after_watchers(int ret){
        record_now(&m_result.events, hold_events(ret));
        bool battle = ret == 2 || ret == 4;
        if (ret == 0 || ret == 1){
            battle = ret == 0
                ? battle_follows(m_stream, m_context, FLASH_BATTLE_WAIT)
                : black_screen_was_battle(m_stream, m_context);
            if (!battle){
                m_result.warp.fade = ret == 0 ? WarpFade::WHITE : WarpFade::BLACK;
                return {ChunkNext::STOP, WalkStop::TRANSITION};
            }
        }
        if (battle && m_spec.wild == WildPolicy::STOP_AT){
            m_stream.log("[Walk] " + m_spec.label + ": a battle started; a trainer's here.");
            return {ChunkNext::STOP, WalkStop::DIALOG};
        }
        if (battle){
            escape_battle("wild battle; running.", BattleMovement::NONE);
            return {ChunkNext::NEXT_CHUNK, WalkStop::LIMIT};
        }
        if (ret == 3){
            return {ChunkNext::STOP, WalkStop::DIALOG};
        }
        return {ChunkNext::LOOK, WalkStop::LIMIT};
    }

    ChunkVerdict look(){
        m_context.wait_for_all_requests();
        VideoSnapshot after = snapshot_or_fail(m_stream, m_spec.label);
        const double change = walk_screen_change(*m_before.frame, *after.frame);
        m_stream.log("[Walk] " + m_spec.label + ": " + std::to_string(m_result.walked.count()) +
            "ms, screen change " + std::to_string(change) + ".");
        if (change > WALK_SCENE_CHANGE && m_spec.wild == WildPolicy::STOP_AT && battle_follows(m_stream, m_context)){
            m_stream.log("[Walk] " + m_spec.label + ": a battle started; a trainer's here.");
            return {ChunkNext::STOP, WalkStop::DIALOG};
        }
        if (change > WALK_SCENE_CHANGE && battle_follows(m_stream, m_context)){
            escape_battle("wild battle (leaf opening); running.", BattleMovement::STEP_MOVED);
            return {ChunkNext::NEXT_CHUNK, WalkStop::LIMIT};
        }
        if (change > WALK_SCENE_CHANGE){
            const WarpFade fade = uniform_fade(*after.frame);
            if (fade != WarpFade::NONE){
                m_result.warp.fade = fade;
                return {ChunkNext::STOP, WalkStop::TRANSITION};
            }
        }
        //  Two still chunks in a row, so one dropped frame does not stop us. A
        //  frame exactly the same is a stalled video or a game hitch, not a wall:
        //  standing at a wall still animates.
        if (change == 0){
            m_before = std::move(after);
            return {ChunkNext::NEXT_CHUNK, WalkStop::LIMIT};
        }
        //  For D-pad taps outside fixed-camera indoor rooms, a real step
        //  scrolls the viewport across both rows and columns (45%+ each),
        //  whereas bumps, passing NPCs, and localized flashes stay narrow.
        const bool still = m_spec.input == WalkInput::TAPS
            ? !tap_chunk_moved(*m_before.frame, *after.frame, change)
            : change < WALK_BLOCKED_CHANGE;
        if (!still){
            //  Mid-leg, a quiet tap followed by a moving one moved too (r67).
            //  Do not credit a leading still tap (moved_chunks == 0): when
            //  facing was unknown, the first 160 ms tap can turn in place.
            m_result.moved_chunks += 1 + (m_spec.input == WalkInput::TAPS && m_result.moved_chunks > 0 ? m_unchanged : 0);
        }else if (m_unchanged == 0){
            m_before_still = m_before;
        }
        m_unchanged = still ? m_unchanged + 1 : 0;
        if (m_unchanged >= 2){
            return {ChunkNext::STOP, WalkStop::BLOCKED};
        }
        m_before = std::move(after);
        return {ChunkNext::NEXT_CHUNK, WalkStop::LIMIT};
    }

    bool tap_chunk_moved(const ImageViewRGB32& before, const ImageViewRGB32& after, double change){
        if (indoors(after)){
            return change >= WALK_TAP_BLOCKED_CHANGE;
        }
        const PixelChangeCoverage cov = walk_pixel_coverage(before, after);
        m_stream.log(std::format("[Walk] {}: coverage rows {:.0f}% cols {:.0f}% px {:.0f}% ({}).",
            m_spec.label, cov.changed_rows * 100.0, cov.changed_cols * 100.0, cov.changed_pixels * 100.0,
            cov.scrolled() ? "moved" : "still"));
        return cov.scrolled();
    }

    //  What hold()'s watcher `ret` saw (see after_watchers()).
    static ScreenEvents hold_events(int ret){
        switch (ret){
        case 0:
            return {ScreenEvent::FADE_WHITE};
        case 1:
            return {ScreenEvent::FADE_BLACK};
        case 2:
        case 4:
            return {ScreenEvent::BATTLE_STARTED};
        case 3:
            return {ScreenEvent::DIALOG_BOX};
        default:
            return {};
        }
    }

    enum class BattleMovement{ NONE, STEP_MOVED };
    void escape_battle(const std::string& what, BattleMovement movement){
        record_now(&m_result.events, {ScreenEvent::BATTLE_STARTED});
        m_result.wild_battles++;
        if (m_chunks <= 1 && movement == BattleMovement::NONE){
            m_result.origin = WalkOrigin::MAY_PRECEDE_LEG;
        }
        if (m_spec.input == WalkInput::TAPS){
            //  Preserve the reporting credit; callers must carry uncertain
            //  pose after an encounter rather than infer a completed tile.
            m_result.moved_chunks++;
        }
        m_stream.log("[Walk] " + m_spec.label + ": " + what);
        m_escape(m_stream, m_context);
        m_context.wait_for_all_requests();
        record_now(&m_result.events, {});
        m_moved_at_battle = m_result.moved_chunks;
        m_before = snapshot_or_fail(m_stream, m_spec.label);
        m_unchanged = 0;
    }

    WalkResult finish(WalkStop stop){
        m_result.stop = stop;
        bool late_battle = false;
        if (m_spec.wild == WildPolicy::RUN_FROM && (stop == WalkStop::LIMIT || stop == WalkStop::BLOCKED) &&
            run_from_late_encounter(m_stream, m_context, m_escape, m_spec.label, &m_result.events)
        ){
            m_result.wild_battles++;
            m_moved_at_battle = m_result.moved_chunks;
            late_battle = true;
            if (m_chunks <= 1 && m_result.moved_chunks <= 1){
                m_result.origin = WalkOrigin::MAY_PRECEDE_LEG;
            }
        }
        //  When the final tap of a TAPS leg lagged during frame drops at its
        //  800ms check (m_unchanged == 1 at WalkStop::LIMIT), it finishes
        //  scrolling during the 1200ms late-encounter wait (r4: away_from_barry
        //  "north 2 moved 1" while console arrived at (14, 16)).
        if (!late_battle && m_spec.input == WalkInput::TAPS && stop == WalkStop::LIMIT &&
            m_unchanged == 1 && m_before_still
        ){
            VideoSnapshot after = snapshot_or_fail(m_stream, m_spec.label);
            const double change = walk_screen_change(*m_before_still.frame, *after.frame);
            if (tap_chunk_moved(*m_before_still.frame, *after.frame, change)){
                m_result.moved_chunks++;
            }
        }
        if (m_result.moved_chunks > 1){
            m_result.origin = WalkOrigin::CURRENT_LEG;
        }
        if (m_result.wild_battles > 0){
            m_result.moved_after_battle = m_result.moved_chunks - m_moved_at_battle;
        }
        m_stream.log("[Walk] " + m_spec.label + ": " + walk_stop_name(stop) + " after " +
            std::to_string(m_result.walked.count()) + "ms, " +
            std::to_string(m_result.moved_chunks) + " moved chunks, " +
            std::to_string(m_result.wild_battles) + " wild battle(s).");
        return m_result;
    }

    VideoStream& m_stream;
    ProControllerContext& m_context;
    const WildBattleEscape& m_escape;
    const WalkSpec& m_spec;
    const DpadPosition m_dpad;
    WalkResult m_result{WalkStop::LIMIT, 0ms, 0};
    VideoSnapshot m_before;
    VideoSnapshot m_before_still;
    size_t m_unchanged = 0;
    size_t m_chunks = 0;
    size_t m_moved_at_battle = 0;
    LocationBannerWatcher m_banner;
};

WalkResult walk_until_spec(
    VideoStream& stream, ProControllerContext& context, const WildBattleEscape& escape, const WalkSpec& spec
){
    return WalkUntil(stream, context, escape, spec).run();
}

} // namespace

WalkResult walk_until(
    VideoStream& stream, ProControllerContext& context, const WildBattleEscape& escape,
    JoystickPosition stick, Milliseconds limit, const std::string& label,
    const WalkArrived& arrived
){
    return walk_until_spec(stream, context, escape, {
        .stick = stick, .limit = limit, .label = label, .arrived = arrived,
        .input = straight(stick) ? WalkInput::DPAD : WalkInput::STICK, .wild = WildPolicy::RUN_FROM,
    });
}

WalkResult walk_until_dpad(
    VideoStream& stream, ProControllerContext& context, const WildBattleEscape& escape,
    JoystickPosition stick, Milliseconds limit, const std::string& label,
    const DpadWalkOptions& options
){
    return walk_until_spec(stream, context, escape, {
        .stick = stick, .limit = limit, .label = label, .arrived = options.arrived,
        .input = options.pace == DpadPace::RUN ? WalkInput::DPAD_RUN : WalkInput::DPAD,
        .wild = WildPolicy::RUN_FROM,
    });
}

WalkResult walk_tiles_dpad(
    VideoStream& stream, ProControllerContext& context, const WildBattleEscape& escape,
    JoystickPosition stick, size_t tiles, const std::string& label
){
    return walk_until_spec(stream, context, escape, {
        .stick = stick, .limit = 800ms * tiles, .label = label, .arrived = nullptr,
        .input = WalkInput::TAPS, .wild = WildPolicy::RUN_FROM,
    });
}

WalkResult walk_until_no_wild(
    VideoStream& stream, ProControllerContext& context,
    JoystickPosition stick, Milliseconds limit, const std::string& label
){
    //  With no wild Pokemon any battle is a trainer's, and the walk stops at
    //  it (DIALOG) without running.
    const WildBattleEscape no_wild = [](VideoStream& stream, ProControllerContext&){
        throw InternalProgramError(&stream.logger(), PA_CURRENT_FUNCTION, "walk_until_no_wild() ran from a battle.");
    };
    return walk_until_spec(stream, context, no_wild, {
        .stick = stick, .limit = limit, .label = label, .arrived = nullptr,
        .input = WalkInput::STICK, .wild = WildPolicy::STOP_AT,
    });
}

WalkResult walk_for(
    VideoStream& stream, ProControllerContext& context, const WildBattleEscape& escape,
    JoystickPosition stick, Milliseconds duration, const std::string& label
){
    WalkResult result{WalkStop::LIMIT, duration, 0};
    context.wait_for_all_requests();
    WhiteScreenOverWatcher encounter_flash(COLOR_YELLOW, {0.1, 0.1, 0.8, 0.8});
    BlackScreenWatcher black(COLOR_RED, {0.1, 0.1, 0.8, 0.8}, Pokemon::BDSP_FADE_PROFILE.dark_max_sum, Pokemon::BDSP_FADE_PROFILE.uniform_max_stddev_sum);
    BattleMenuWatcher battle_menu(BattleType::STANDARD, COLOR_YELLOW);
    ShortDialogWatcher dialog(COLOR_YELLOW);
    BattleDialogWatcher battle_dialog(COLOR_YELLOW);
    const int ret = run_until<ProControllerContext>(
        stream, context,
        [&](ProControllerContext& context){
            if (straight(stick)){
                pbf_press_dpad(context, dpad_toward(stick), duration, 0ms);
            }else{
                pbf_move_left_joystick(context, stick, duration, 0ms);
            }
        },
        {{encounter_flash}, {black}, {battle_menu}, {dialog}, {battle_dialog}}
    );
    bool battle = ret == 0 || ret == 2 || ret == 4;
    if (ret == 1){
        battle = black_screen_was_battle(stream, context);
        if (!battle){
            result.stop = WalkStop::TRANSITION;
            result.warp.fade = WarpFade::BLACK;
        }
    }
    if (battle){
        result.wild_battles = 1;
        stream.log("[Walk] " + label + ": wild battle; running.");
        escape(stream, context);
        context.wait_for_all_requests();
    }
    if (ret == 3){
        result.stop = WalkStop::DIALOG;
    }
    //  An encounter after the hold leaves us where the walk ended, so it does
    //  not count as cutting the walk short.
    if (ret < 0){
        run_from_late_encounter(stream, context, escape, label);
    }
    stream.log("[Walk] " + label + ": " + walk_stop_name(result.stop) + " after a " +
        std::to_string(duration.count()) + "ms hold, " + std::to_string(result.wild_battles) + " wild battle(s).");
    return result;
}

WalkResult walk_to_talk(
    VideoStream& stream, ProControllerContext& context, const WildBattleEscape& escape,
    JoystickPosition stick, Milliseconds limit, const std::string& label
){
    WalkResult total{WalkStop::LIMIT, 0ms, 0};
    while (total.walked < limit){
        const WalkResult step = walk_until(stream, context, escape, stick,
            std::min<Milliseconds>(400ms, limit - total.walked), label);
        total.walked += step.walked;
        total.wild_battles += step.wild_battles;
        if (step.stop == WalkStop::DIALOG || step.stop == WalkStop::TRANSITION){
            total.stop = step.stop;
            return total;
        }
        ShortDialogWatcher dialog(COLOR_YELLOW);
        const int ret = run_until<ProControllerContext>(
            stream, context,
            [](ProControllerContext& context){
                pbf_press_button(context, BUTTON_A, 80ms, 720ms);
            },
            {{dialog}}
        );
        if (ret == 0){
            total.stop = WalkStop::DIALOG;
            stream.log("[Walk] " + label + ": talking after " + std::to_string(total.walked.count()) + "ms.");
            return total;
        }
    }
    stream.log("[Walk] " + label + ": nobody to talk to within " + std::to_string(limit.count()) + "ms.");
    return total;
}

WalkProbe probe_walk(
    VideoStream& stream, ProControllerContext& context,
    JoystickPosition stick, Milliseconds limit,
    double moving_change, const std::string& label
){
    WalkProbe result;
    context.wait_for_all_requests();
    WalkProbeSampler sampler(result, moving_change, current_time());
    run_until<ProControllerContext>(
        stream, context,
        [&](ProControllerContext& context){
            pbf_move_left_joystick(context, stick, limit, 0ms);
        },
        {{sampler}}
    );
    context.wait_for_all_requests();
    stream.log("[Walk] " + label + ": probe moved from " + std::to_string(result.first_move.count()) +
        "ms to " + std::to_string(result.last_move.count()) + "ms.");
    return result;
}

WalkResult walk_to_wall(
    VideoStream& stream, ProControllerContext& context, const WildBattleEscape& escape,
    JoystickPosition stick, Milliseconds limit, const std::string& label
){
    const WalkResult result = walk_until(stream, context, escape, stick, limit, label);
    if (result.stop == WalkStop::DIALOG || result.stop == WalkStop::TRANSITION){
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::SEND_ERROR_REPORT,
            label + ": " + walk_stop_name(result.stop) + " instead of a wall.", stream);
    }
    if (result.stop == WalkStop::LIMIT){
        stream.log("[Walk] " + label + ": held for the whole limit without seeing the stop; taking the wall as reached.");
    }
    return result;
}

WalkResult walk_expecting(
    VideoStream& stream, ProControllerContext& context, const WildBattleEscape& escape,
    JoystickPosition stick, Milliseconds limit, const std::string& label,
    const WalkExpectation& expected
){
    const WalkResult result = walk_until(stream, context, escape, stick, limit, label, expected.arrived);
    if (result.stop != expected.stop){
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::SEND_ERROR_REPORT,
            label + ": expected " + walk_stop_name(expected.stop) + ", got " +
            walk_stop_name(result.stop) + ".", stream);
    }
    return result;
}


} // namespace PokemonBDSP
} // namespace NintendoSwitch
} // namespace PokemonAutomation
