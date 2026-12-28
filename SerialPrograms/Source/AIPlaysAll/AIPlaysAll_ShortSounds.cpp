/*  AIPlaysAll Short Sounds
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <string>
#include <QAudioFormat>
#include <QAudioSink>
#include <QSpan>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_ShortSounds.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


ShortSounds::ShortSounds(std::vector<std::vector<float>> sounds)
    : m_sounds(std::move(sounds))
{}

void ShortSounds::play(uint8_t sound, uint8_t volume){
    uint32_t last = m_asked.load(std::memory_order_relaxed);
    uint32_t next;
    do{
        next = ((last >> 16) + 1) << 16 | (uint32_t)sound << 8 | volume;
    }while (!m_asked.compare_exchange_weak(last, next, std::memory_order_relaxed));
}

void ShortSounds::fill(float* out, size_t frames, size_t channels, int rate){
    const uint32_t asked = m_asked.load(std::memory_order_relaxed);
    if (asked != m_taken){
        m_taken = asked;
        const size_t sound = asked >> 8 & 0xff;
        m_playing = sound < m_sounds.size() ? &m_sounds[sound] : nullptr;
        m_volume = (float)(asked & 0xff) / 100;
        m_position = 0;
    }
    //  Speakers often run at 48000: read between the samples.
    const double step = (double)RATE / rate;
    for (size_t frame = 0; frame < frames; frame++){
        float value = 0;
        if (m_playing != nullptr){
            const size_t at = (size_t)m_position;
            if (at < m_playing->size()){
                const float here = (*m_playing)[at];
                const float after = at + 1 < m_playing->size() ? (*m_playing)[at + 1] : 0;
                value = m_volume * (here + (float)(m_position - (double)at) * (after - here));
                m_position += step;
            }else{
                m_playing = nullptr;
            }
        }
        out = std::fill_n(out, channels, value);
    }
}



Speakers::Speakers(std::shared_ptr<ShortSounds> sounds)
    : m_sounds(std::move(sounds))
{
    open();
    //  Headphones that are plugged in during a countdown get its beeps too.
    QObject::connect(&m_devices, &QMediaDevices::audioOutputsChanged, &m_devices, [this]{ open(); });
}
Speakers::~Speakers() = default;

void Speakers::open(){
    const QAudioDevice device = QMediaDevices::defaultAudioOutput();
    if (m_sink != nullptr && device == m_device && m_sink->state() != QAudio::StoppedState){
        return;
    }
    m_sink.reset();
    m_device = device;
    if (device.isNull()){
        return;
    }
    QAudioFormat format = device.preferredFormat();
    format.setSampleFormat(QAudioFormat::Float);
    const int rate = format.sampleRate();
    const int channels = format.channelCount();
    if (rate <= 0 || channels <= 0){
        return;
    }
    m_sink = std::make_unique<QAudioSink>(device, format);
    m_sink->start([sounds = m_sounds.get(), rate, channels](QSpan<float> out){
        sounds->fill(out.data(), (size_t)out.size() / (size_t)channels, (size_t)channels, rate);
    });
}



namespace{

class Test_ShortSounds : public UnitTest{
public:
    Test_ShortSounds()
        : UnitTest("AIPlaysAll::ShortSounds")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        std::string failures;
        auto check = [&](bool ok, const char* what){
            if (!ok){
                failures += (failures.empty() ? "" : ", ") + std::string(what);
            }
        };

        ShortSounds sounds({{0.5f, 0.25f, -0.5f}, std::vector<float>(441, 1.0f)});
        std::vector<float> out(8, 9.0f);
        const auto next = [&](size_t channels, int rate){
            std::fill(out.begin(), out.end(), 9.0f);
            sounds.fill(out.data(), out.size() / channels, channels, rate);
            return out;
        };
        const std::vector<float> silence(8, 0.0f);
        check(next(1, ShortSounds::RATE) == silence, "silence before the first sound");
        sounds.play(0);
        check(next(1, ShortSounds::RATE) == std::vector<float>{0.5f, 0.25f, -0.5f, 0, 0, 0, 0, 0}, "a sound, at once");
        check(next(1, ShortSounds::RATE) == silence, "silence after it");
        sounds.play(0, 50);
        check(next(2, ShortSounds::RATE) == std::vector<float>{0.25f, 0.25f, 0.125f, 0.125f, -0.25f, -0.25f, 0, 0}, "half as loud, in two channels");
        sounds.play(0);
        check(next(1, 2 * ShortSounds::RATE) == std::vector<float>{0.5f, 0.375f, 0.25f, -0.125f, -0.5f, -0.25f, 0, 0}, "as long at another rate");
        sounds.play(1);
        next(1, ShortSounds::RATE);
        sounds.play(0);
        check(next(1, ShortSounds::RATE)[1] == 0.25f, "the last one counts");
        sounds.play(0);
        next(1, ShortSounds::RATE);
        sounds.play(0);
        check(next(1, ShortSounds::RATE)[0] == 0.5f, "the same one again");
        sounds.play(7);
        check(next(1, ShortSounds::RATE) == silence, "a sound that is not there");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_ShortSounds(UnitTestDatabase& database){
    database.add<Test_ShortSounds>();
}



}
}
