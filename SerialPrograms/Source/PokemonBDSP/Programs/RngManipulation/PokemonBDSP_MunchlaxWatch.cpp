/*  BDSP Munchlax Watch
 *
 *  From: AIPlaysAll
 *
 */

#include <stdint.h>
#include <algorithm>
#include <chrono>
#include <utility>
#include <vector>
#include "Common/Cpp/PrettyPrint.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "PokemonBDSP/Inference/PokemonBDSP_DialogDetector.h"
#include "PokemonBDSP/Inference/Rng/PokemonBDSP_BlinkExtraction.h"
#include "PokemonBDSP_MunchlaxWatch.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace Pokemon;


const double TOLERANCE_SECONDS = 0.10;

const BdspEyeTemplate MUNCHLAX_EYE{
    "Munchlax",
    {0.3880, 0.6398, 0.0104, 0.0296},
    {0.3828, 0.6306, 0.0208, 0.0481},
};


EyeCaptureResult record_munchlax_eye(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    double fps = env.console.video().fps_source();
    if (0 < fps && fps < 25){
        env.log("Capture is at " + tostr_default(fps) + " fps, which may be too slow to time the blinks.",
            COLOR_ORANGE);
    }

    env.log("Recording Munchlax's open eye.");
    return record_eye_templates(
        env.logger(), env.console.video(), static_cast<CancellableScope&>(context), {MUNCHLAX_EYE}
    );
}


MunchlaxNudge::MunchlaxNudge()
    : m_next(current_time() + 180s)
{}
void MunchlaxNudge::run_if_due(ProControllerContext& context){
    if (current_time() < m_next){
        return;
    }
    pbf_move_right_joystick(context, {1.0, 0.0}, 80ms, 0ms);
    context.wait_for_all_requests();
    m_next = current_time() + 180s;
}


//  some gaps are too near a bucket boundary to be read (roughly a third at the default tolerance)
static size_t count_usable(const std::vector<double>& intervals, double tolerance){
    size_t usable = 0;
    for (double gap : intervals){
        uint32_t bucket = 0;
        double margin = 0;
        if (bdsp_pokemon_blink_bucket_with_margin(gap, bucket, margin) && margin >= tolerance){
            usable++;
        }
    }
    return usable;
}

static std::vector<double> intervals_of(const std::vector<Blink>& blinks){
    std::vector<double> intervals;
    if (blinks.size() < 2){
        return intervals;
    }
    intervals.reserve(blinks.size() - 1);
    for (size_t c = 1; c < blinks.size(); c++){
        intervals.emplace_back(blinks[c].seconds - blinks[c - 1].seconds);
    }
    return intervals;
}


MunchlaxSolution watch_munchlax_for_state(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    CancellableScope& scope, const EyeBlinkWatcher& watcher,
    BlinkCollectionDisplay& display
){
    MunchlaxSolution ret;

    size_t expected = recommended_pokemon_blink_count(TOLERANCE_SECONDS);
    env.log("Watching Munchlax blink.");

    //  how many blinks are needed comes down to luck
    WallClock deadline = current_time() + 1500s;
    MunchlaxNudge nudge;

    bool have_candidate = false;
    Xorshift128State candidate;
    size_t candidate_blinks = 0;
    double threshold = -1;    //  set once, as soon as enough blinks have been seen

    size_t blink_count = 0;
    while (true){
        if (current_time() >= deadline){
            ret.result.failure_reason =
                "No seed confirmed after 1500 seconds. Check the overlay box is on Munchlax's eye.";
            return ret;
        }

        scope.wait_until(std::min(deadline, current_time() + 1s));

        nudge.run_if_due(context);

        std::vector<BlinkMatchSample> samples = watcher.samples();
        if (samples.empty()){
            continue;
        }
        if (threshold <= 0){
            threshold = blink_threshold(samples);
            if (threshold <= 0){
                display.set_note("Determining blink threshold...");
                continue;
            }
            env.log("Blink threshold: " + tostr_fixed(threshold, 3) + ".");
        }
        std::vector<Blink> blinks = extract_blinks(samples, threshold);
        //  No need to go further until another blink is recorded
        if (blinks.size() == blink_count){
            continue;
        }
        blink_count = blinks.size();

        std::vector<double> intervals = intervals_of(blinks);
        size_t usable = count_usable(intervals, TOLERANCE_SECONDS);

        display.set_progress(blinks.size(), expected);
        env.log(std::to_string(blinks.size()) + " blinks, " + std::to_string(usable) + " usable.");

        //  Each usable gap pins four bits, so 128 bits needs 32 of them.
        if (usable < 32){
            continue;
        }
        //  A candidate is confirmed by 6 more blinks.
        if (have_candidate && blinks.size() < candidate_blinks + 6){
            continue;
        }

        PokemonBlinkSolveRequest request;
        request.intervals = intervals;
        request.tolerance_seconds = TOLERANCE_SECONDS;
        PokemonBlinkSolveResult result = solve_state_from_pokemon_blinks(request, nullptr);
        if (!result.success){
            continue;
        }

        if (have_candidate && result.state == candidate){
            ret.result = result;
            ret.blinks = blinks.size();
            ret.threshold = threshold;
            return ret;
        }
        if (have_candidate){
            //  Two different answers means at least one came from a bad reading
            env.log("The provisional state changed. Confirming again.", COLOR_ORANGE);
        }else{
            env.log("Provisional state " + result.state.to_string() + ". Confirming.");
        }
        have_candidate = true;
        candidate = result.state;
        candidate_blinks = blinks.size();
    }
}


//  The white part of the box that Rowan's text is in, and the grey part with the arrow.
const ImageFloatBox INTRO_TEXT(0.215, 0.835, 0.575, 0.125);
const ImageFloatBox INTRO_ARROW(0.812, 0.920, 0.022, 0.040);

ImageRGB32 read_intro_text(const ImageViewRGB32& screen){
    if (!screen || !ShortDialogDetector().detect(screen)){
        return ImageRGB32();
    }
    return crop_at_reference_scale(screen, INTRO_TEXT);
}
bool is_same_intro_text(const ImageViewRGB32& a, const ImageViewRGB32& b){
    return eye_crop_similarity(a, b) >= 0.95;
}
bool intro_text_has_arrow(const ImageViewRGB32& screen){
    return image_stats(extract_box_reference(screen, INTRO_ARROW)).stddev.sum() >= 80;
}


bool press_a_until_intro_text(
    VideoStream& stream, ProControllerContext& context,
    const ImageViewRGB32& wanted, Milliseconds timeout
){
    const WallClock deadline = current_time() + timeout;
    WallClock last_press = current_time();
    ImageRGB32 previous;
    while (current_time() < deadline){
        context.wait_for(500ms);
        const VideoSnapshot screen = stream.video().snapshot();
        ImageRGB32 text = screen ? read_intro_text(screen) : ImageRGB32();
        bool press;
        if (text){
            if (is_same_intro_text(text, wanted)){
                return true;
            }
            //  Wait until the whole text is there.
            press = eye_crop_similarity(text, previous) >= 0.99;
        }else{
            //  The title, the language, or something that moves.
            press = current_time() - last_press >= 3s;
        }
        previous = std::move(text);
        if (press){
            pbf_press_button(context, BUTTON_A, 80ms, 320ms);
            context.wait_for_all_requests();
            last_press = current_time();
        }
    }
    return false;
}

}
}
}
