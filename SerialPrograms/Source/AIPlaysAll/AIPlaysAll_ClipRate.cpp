/*  AIPlaysAll Clip Rate
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include "AIPlaysAll_ClipRate.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


size_t clip_fps(size_t fps){
    return std::max(fps, CLIP_FPS);
}


HistoryRate::HistoryRate(size_t fps)
    : m_history{std::chrono::microseconds(1000000 / fps)}
    , m_clip{std::chrono::microseconds(1000000 / CLIP_FPS)}
    , m_needs_more(fps < CLIP_FPS)
{}

void HistoryRate::set_clip(bool on){
    on = on && m_needs_more;
    if (on == m_clip_on){
        return;
    }
    m_clip_on = on;
    m_clip.next = WallClock::min();
}

HistoryRate::Take HistoryRate::take(WallClock timestamp){
    if (m_clip_on && !m_clip.due(timestamp)){
        //  What is due at the user's own rate waits for the next frame that a
        //  clip takes, so that both share it.
        return Take::NO;
    }
    if (m_history.due(timestamp)){
        return Take::HISTORY;
    }
    return m_clip_on ? Take::CLIP_ONLY : Take::NO;
}

bool HistoryRate::Steps::due(WallClock timestamp){
    //  More than one interval ahead: the computer's clock was set back.
    //  Without a new start nothing is due until it is that late again.
    if (next == WallClock::min() || next - timestamp > interval){
        next = timestamp;
    }
    if (timestamp < next){
        return false;
    }
    //  Whole intervals from the first frame, not from this one: no drift. Over
    //  a gap in the video it goes on after the gap (the gap is filled when the
    //  video is written).
    while (next <= timestamp){
        next += interval;
    }
    return true;
}


std::pair<int, int> video_size_within(int width, int height, size_t frames, uint64_t max_bytes){
    const double most = (double)max_bytes * 8 / (double)std::max<size_t>(frames, 1);
    const double pixels = (double)width * height;
    if (max_bytes == 0 || pixels <= most){
        return {width, height};
    }
    //  Encoders work in blocks of 16, and the colors have half the height.
    const int new_width = std::max((int)(width * std::sqrt(most / pixels)) / 16, 1) * 16;
    const int new_height = std::max((int)((double)new_width * height / width) / 2, 1) * 2;
    return {new_width, new_height};
}


}
}
