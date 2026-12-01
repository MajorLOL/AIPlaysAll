/*  AIPlaysAll: recorded runs, replayed as tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A run on a console (or on mGBA) that went wrong becomes a test: the
 *  frames of its last seconds are kept, and every build plays them again
 *  through the same watcher the program used. When a threshold of a reader
 *  changes, the build sees at once whether the recorded run still comes out
 *  the same. After GamePilot's recorded runs and the frame replay of
 *  dayfine's fork of Pokemon Automation (both MIT); ReplayFrameSource and
 *  replay_until() are his.
 *
 *  A recording is a folder of frames named by their time in ms from its
 *  start ("0.png", "50.png", ...). A frame shows until the next one. One
 *  thread, no real time: the replay looks at the frames of a window, one
 *  look per period (the inference loop's 50 ms), as run_until/wait_until do.
 *
 *  A case is such a folder with a "case.json":
 *      {
 *          "why": "what happened on the console",
 *          "watcher": "black_screen_over" | "black_screen" | "white_screen_over",
 *          "start_ms": 0, "end_ms": 8000,
 *          "expect": "stops" | "no_stop",
 *          "at_min_ms": 1500, "at_max_ms": 1700
 *      }
 *  The cases are in the repository's folder FrameReplay (next to Source),
 *  run by the unit test "AIPlaysAll::FrameReplay". To make one from the error
 *  report's Video.mp4 (20 frames a second, the last 20 seconds):
 *      ffmpeg -sseof -20 -i Video.mp4 -vf fps=20 %d.png
 *      for f in *.png; do n=${f%.png}; mv "$f" "x$(( (n - 1) * 50 )).png"; done
 *      for f in x*.png; do mv "$f" "${f#x}"; done
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_FrameReplay_H
#define PokemonAutomation_AIPlaysAll_FrameReplay_H

#include <memory>
#include <string>
#include <vector>
#include "Common/Cpp/Time.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  One recorded frame: when it showed, from the recording's start, and the
//  image, or the file it loads from on first use.
struct ReplayFrame{
    Milliseconds at = Milliseconds(0);
    std::string file = {};
    std::shared_ptr<const ImageRGB32> image = {};
};

//  Recorded frames, served by virtual time. Not thread-safe: images load on
//  first use.
class ReplayFrameSource{
public:
    explicit ReplayFrameSource(std::vector<ReplayFrame> frames);

    //  Every "<ms>.png" in "folder". Throws FileException if it has none.
    static ReplayFrameSource from_folder(const std::string& folder);

    size_t size() const{
        return m_frames.size();
    }
    //  When the last frame showed.
    Milliseconds last_frame() const;

    //  The frame showing at "at": the last one at or before it, stamped
    //  "origin + at". None before the first frame.
    VideoSnapshot frame_at(Milliseconds at, WallClock origin) const;

private:
    mutable std::vector<ReplayFrame> m_frames;
};

//  How often a replay looks: the inference loop's default period.
constexpr Milliseconds REPLAY_PERIOD = Milliseconds(50);

//  The part of a recording a watcher watched, in ms from its start, the end
//  excluded.
struct ReplayWindow{
    Milliseconds start = Milliseconds(0);
    Milliseconds end = Milliseconds(0);
};

//  The first callback that stopped a replay, and when.
struct ReplayHit{
    //  Its index in the callbacks; -1 if none did.
    int index = -1;
    Milliseconds at = Milliseconds(0);
};

//  Feeds "callbacks" the frames of "window", one look per "period", each
//  callback in order on each look, until one returns true.
ReplayHit replay_until(
    const ReplayFrameSource& source, ReplayWindow window,
    const std::vector<VisualInferenceCallback*>& callbacks,
    WallClock origin, Milliseconds period = REPLAY_PERIOD
);


//  A case (case.json, above): empty if it came out as expected, else why
//  not. "folder" holds case.json and the frames.
std::string run_replay_case(const std::string& folder);

//  The folder of the cases: "FrameReplay" in the working folder or one of
//  the four above it (the build's folder is SerialPrograms/bin/<config>),
//  or the environment's AIPLAYSALL_FRAME_REPLAY. Empty if there is none.
std::string find_replay_cases();


//  The unit tests: the replay itself on made-up frames, then every case.
void add_tests_FrameReplay(UnitTestDatabase& database);


}
}
#endif
