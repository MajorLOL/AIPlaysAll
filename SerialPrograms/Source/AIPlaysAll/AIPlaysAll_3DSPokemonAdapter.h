/*  AIPlaysAll Pokémon on the Nintendo 3DS: the way to the 3DS
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Handheld (AIPlaysAll_3DSPokemonHunt.h) on what AIPlaysAll_3DSLink.h has: a
 *  pad that sends a PadState, and a stream with the latest pictures.
 *
 *  Pad needs:     void send(const PadState&); void release();
 *  Stream needs:  latest() with top, bottom (QImage), top_ms, bottom_ms on the
 *                 clock of "clock_ms"; error() (QString); rest(ms); stop().
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_3DSPokemonAdapter_H
#define PokemonAutomation_AIPlaysAll_3DSPokemonAdapter_H

#include <stdint.h>
#include <algorithm>
#include <chrono>
#include <memory>
#include <string>
#include <utility>
#include "Common/Cpp/CancellableScope.h"
#include "AIPlaysAll_3DSLink.h"
#include "AIPlaysAll_3DSPokemonHunt.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ThreeDS{
namespace Hunts{


template <typename Pad, typename Stream>
class ConsoleHandheld : public Handheld{
public:
    ConsoleHandheld(CancellableScope& scope, std::unique_ptr<Pad> pad, std::unique_ptr<Stream> stream, int64_t (*clock_ms)())
        : m_scope(scope)
        , m_pad(std::move(pad))
        , m_stream(std::move(stream))
        , m_clock_ms(clock_ms)
    {}
    virtual ~ConsoleHandheld(){
        m_pad->release();
        m_stream->stop();
    }

    //  Sent again every 50 ms (UDP can lose a packet).
    virtual void keep(const PadState& state, int ms) override{
        const int64_t end = m_clock_ms() + ms;
        for (;;){
            m_pad->send(state);
            const int64_t left = end - m_clock_ms();
            if (left <= 0){
                return;
            }
            m_scope.wait_for(std::chrono::milliseconds(std::min<int64_t>(left, 50)));
        }
    }
    virtual void release() override{
        m_pad->release();
    }
    virtual void before_reset() override{
        m_stream->rest(RESET_REST_MS);
    }
    virtual void wait(int ms) override{
        m_scope.wait_for(std::chrono::milliseconds(ms));
    }
    virtual int64_t now_ms() const override{
        return m_clock_ms();
    }
    virtual Shot latest() override{
        const auto now = m_stream->latest();
        Shot shot;
        shot.top = now.top;
        shot.bottom = now.bottom;
        shot.top_ms = now.top_ms;
        shot.bottom_ms = now.bottom_ms;
        return shot;
    }
    virtual std::string trouble() const override{
        return m_stream->error().toStdString();
    }

private:
    CancellableScope& m_scope;
    std::unique_ptr<Pad> m_pad;
    std::unique_ptr<Stream> m_stream;
    int64_t (*const m_clock_ms)();
};


}
}
}
}
#endif
