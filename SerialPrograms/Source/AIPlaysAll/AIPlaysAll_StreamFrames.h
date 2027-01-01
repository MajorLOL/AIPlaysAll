/*  AIPlaysAll Stream Frames: which picture of the card goes in the stream
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The stream without OBS makes a picture at fixed times, and took the newest
 *  one of the capture card at the moment its thread woke up. On a computer
 *  that is full (three installations, a browser with the stream: 97% on 29
 *  December 2026) it wakes up late: the same picture went out twice and the
 *  next step was twice as large, or pictures were left out.
 *
 *  So the pictures of the last moments are kept with the time they were made,
 *  and each picture of the stream gets the one of its own time, also when it
 *  is made late. The stream catches up when it is a bit late; only what is
 *  later than that is left out.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_StreamFrames_H
#define PokemonAutomation_AIPlaysAll_StreamFrames_H

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <cstdlib>
#include <deque>
#include <utility>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DirectStream{


//  All times are in microseconds.

//  The picture of the stream is that of the card of this long ago: pictures of
//  the card that come a bit late on a busy computer are there in time.
constexpr int64_t FRAME_DELAY_US = 25000;
//  How late the stream may be before pictures are left out.
constexpr int64_t CATCH_UP_US = 250000;

//  How many pictures of the stream ("fps" a second) to leave out when the next
//  one is "late_us" late: 0 as long as it can catch up.
inline int64_t pictures_to_leave_out(int64_t late_us, int fps){
    return std::max<int64_t>(0, (late_us - CATCH_UP_US) * fps / 1000000);
}


//  The time a picture was made, on the clock of the computer. The card says
//  when it made each picture, on a clock of its own, very evenly; when they
//  come here differs by many milliseconds on a busy computer.
class FrameClock{
public:
    //  "arrived": now; "made": the card's own time (0 or less: not known).
    int64_t time(int64_t arrived, int64_t made){
        int64_t out = arrived;
        if (made > 0){
            const int64_t offset = arrived - made;
            //  The smallest difference is that of a picture that came without
            //  delay. It may grow slowly (two clocks never run the same). A
            //  jump: the card was opened again.
            m_offset = m_known && std::abs(offset - m_offset) < JUMP_US
                ? std::min(m_offset + DRIFT_US, offset)
                : offset;
            m_known = true;
            out = made + m_offset;
        }else{
            m_known = false;
        }
        m_last = std::max(m_last + 1, out);
        return m_last;
    }

private:
    static constexpr int64_t JUMP_US = 500000;
    static constexpr int64_t DRIFT_US = 5;

    bool m_known = false;
    int64_t m_offset = 0;
    int64_t m_last = 0;
};


//  The pictures of the last moments. Not safe for threads by itself.
template <class Frame>
class StreamFrames{
public:
    struct Item{
        Frame frame{};
        int64_t time = 0;
        uint64_t serial = 0;        //  counts up; 0: no picture
    };

    void clear(){
        m_items.clear();
    }

    //  A picture of the card ("arrived" and "made": see FrameClock).
    void add(Frame frame, int64_t arrived, int64_t made){
        const int64_t time = m_clock.time(arrived, made);
        m_items.push_back({std::move(frame), time, ++m_serial});
        while (m_items.size() > MOST || (m_items.size() > 1 && m_items[1].time <= time - KEPT_US)){
            m_items.pop_front();
        }
    }
    //  The picture of "time": the newest one that is not of later, or else the
    //  first there is. The ones before it are let go. serial 0: none yet.
    Item at(int64_t time){
        while (m_items.size() > 1 && m_items[1].time <= time){
            m_items.pop_front();
        }
        return m_items.empty() ? Item() : m_items.front();
    }
    size_t size() const{
        return m_items.size();
    }

private:
    //  Enough for a stream that is CATCH_UP_US late: two or three pictures
    //  while it is in time, about 20 (of 3 MB, at 1080p) when it is that late.
    static constexpr int64_t KEPT_US = CATCH_UP_US + 2 * FRAME_DELAY_US;
    static constexpr size_t MOST = 24;

    FrameClock m_clock;
    std::deque<Item> m_items;
    uint64_t m_serial = 0;
};


}
}
}
#endif
