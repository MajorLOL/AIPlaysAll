/*  AIPlaysAll Clip Rate
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Which frames of the video the stream history keeps, so that the clip of a
 *  shiny (AIPlaysAll_ShinyClip.h) shows it.
 *
 *  The history is kept at the user's "Video Frames per second", 2 at first:
 *  enough to see what went wrong before an error, but the sparkles of a shiny
 *  are over in 0.7 seconds. A program that can meet a shiny asks for more
 *  (ShinyClipScope) while it runs. The last CLIP_LENGTH is then kept at
 *  CLIP_FPS, and what is older only at the user's rate, as always:
 *
 *    - Memory: a JPEG of 1280 x 720 of FireRed is about 125 KB. The 30 seconds
 *      of the history are 60 of them (7 MB) at 2 a second, 216 (26 MB) this
 *      way, and would be 450 (55 MB) at 15 a second.
 *    - Processor: a frame of 1920 x 1080 takes about 5 ms to convert, scale and
 *      compress (measured on Linux), so 15 a second are 7% of one core. In the
 *      history of 5 a second it took 20 ms or more (CHANGES.md).
 *    - The video of an error report has only the frames of the user's rate: it
 *      is as long and as large as without a clip.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClipRate_H
#define PokemonAutomation_AIPlaysAll_ClipRate_H

#include <stddef.h>
#include <stdint.h>
#include <chrono>
#include <iterator>
#include <utility>
#include "Common/Cpp/Time.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  Long enough for the message, the reading of the species and the 2 seconds
//  that some hunts hold Capture, which all come between the sparkles and the
//  clip.
constexpr std::chrono::seconds CLIP_LENGTH{12};
constexpr size_t CLIP_FPS = 15;

//  The rate of a clip, when the user's own is "fps": a higher one stays.
size_t clip_fps(size_t fps);


//  Says for each frame of the video whether the history keeps it.
class HistoryRate{
public:
    enum class Take{
        NO,
        HISTORY,    //  Due at the user's own rate.
        CLIP_ONLY,  //  One more, for a clip.
    };

    explicit HistoryRate(size_t fps);

    void set_clip(bool on);

    //  For each frame, in order.
    Take take(WallClock timestamp);

private:
    struct Steps{
        std::chrono::microseconds interval;
        WallClock next = WallClock::min();

        bool due(WallClock timestamp);
    };

    Steps m_history;
    Steps m_clip;
    //  The user's own rate is not enough for a clip.
    const bool m_needs_more;
    bool m_clip_on = false;
};


//  Drops what the history no longer keeps, after a new frame: everything
//  before the "window", and the frames that were only for a clip once they are
//  older than that. "frames": the oldest first. Frames that are later than the
//  new one are from before the computer's clock was set back. They go too: they
//  would keep everything until it is that late again.
template <typename Frames>
void drop_old_frames(Frames& frames, std::chrono::seconds window){
    if (frames.empty()){
        return;
    }
    const WallClock latest = frames.back().timestamp;
    while (frames.size() > 1 && std::prev(frames.end(), 2)->timestamp > latest){
        frames.erase(std::prev(frames.end(), 2));
    }
    while (frames.front().timestamp < latest - window){
        frames.pop_front();
    }
    for (auto iter = frames.begin(); iter != frames.end() && iter->timestamp < latest - CLIP_LENGTH;){
        iter = iter->clip_only ? frames.erase(iter) : std::next(iter);
    }
}


//  The size to write a video of "frames" frames in, so that the file stays
//  within "max_bytes" (0: no limit). Windows' encoder is asked for one bit a
//  pixel (bitRate in OpenCV's cap_msmf.cpp, nothing to set there), and a
//  picture that moves uses most of that: 12 seconds of 1280 x 720 at 15 frames
//  a second would be up to 20 MB. Never larger than it is.
std::pair<int, int> video_size_within(int width, int height, size_t frames, uint64_t max_bytes);


}
}
#endif
