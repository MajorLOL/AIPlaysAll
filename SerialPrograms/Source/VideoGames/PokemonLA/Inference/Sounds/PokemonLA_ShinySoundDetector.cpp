/*  Shiny Sound Detector
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonTools/Audio/SpectrogramMatcher.h"
#include "CommonTools/Audio/AudioTemplateCache.h"
#include "CommonFramework/Recording/StreamHistorySession.h"
#include "Tests/TestUtils.h"
#include "GameConsole/Framework/ConsoleSystemSession.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "VideoGames/PokemonLA/PokemonLA_Settings.h"
#include "PokemonLA_ShinySoundDetector.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{


ShinySoundDetector::ShinySoundDetector(Logger& logger, DetectedCallback detected_callback)
    // Use a yellow as the detection color because the shiny animation is yellow.
    : AudioPerSpectrumDetectorBase(
        logger,
        "ShinySoundDetector",
        "Shiny sound",
        COLOR_YELLOW,
        detected_callback
    )
{}
ShinySoundDetector::ShinySoundDetector(VideoStream& stream, DetectedCallback detected_callback)
    : ShinySoundDetector(stream.logger(), std::move(detected_callback))
{
    m_shiny_clip.emplace(stream.history());
}


float ShinySoundDetector::get_score_threshold() const{
    return (float)GameSettings::instance().SHINY_SOUND_THRESHOLD;
}

std::unique_ptr<SpectrogramMatcher> ShinySoundDetector::build_spectrogram_matcher(size_t sample_rate){
    return std::make_unique<SpectrogramMatcher>(
        "Shiny Sound",
        AudioTemplateCache::instance().get_throw("PokemonLA/ShinySound", sample_rate),
        SpectrogramMatcher::Mode::SPIKE_CONV, sample_rate,
        GameSettings::instance().SHINY_SOUND_LOW_FREQUENCY
    );
}




class Test_ShinySoundDetector : public UnitTest{
public:
    Test_ShinySoundDetector(std::vector<AudioSpectrum> spectrums, bool expected)
        : UnitTest("PokemonLA::ShinySoundDetector")
        , m_spectrums(std::move(spectrums))
        , m_expected(expected)
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        GameConsole::ConsoleSystemOption option(1);
        GameConsole::ConsoleSystemSession session(option, false, 0, {});
        ConsoleHandle console(session);
        ShinySoundDetector detector(console, [&](float error_coefficient) -> bool{
            return true;
        });

        bool result = detector.process_spectrums(m_spectrums, console.audio());
        TEST_RESULT_EQUAL_STR(result, m_expected);
        return true;
    };

private:
    std::vector<AudioSpectrum> m_spectrums;
    bool m_expected;
};


//  AIPlaysAll: the video is kept for a clip as long as it listens.
class Test_ShinySoundDetectorClip : public UnitTest{
public:
    Test_ShinySoundDetectorClip()
        : UnitTest("PokemonLA::ShinySoundDetector - keeps the video for a clip")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        const auto ignore = [](float) -> bool{ return false; };
        DummyAudioFeed audio;
        DummyVideoFeed video;
        DummyVideoOverlay overlay;
        const StreamHistorySession history(logger);
        VideoStream stream(logger, audio, video, history, overlay);
        {
            ShinySoundDetector detector(stream, ignore);
            TEST_RESULT_COMPONENT_EQUAL_STR(history.clip_users(), (size_t)1, "while it listens");
            ShinySoundDetector without(logger, ignore);
            TEST_RESULT_COMPONENT_EQUAL_STR(history.clip_users(), (size_t)1, "with only a logger");
        }
        TEST_RESULT_COMPONENT_EQUAL_STR(history.clip_users(), (size_t)0, "after it");
        return true;
    }
};


void add_tests_ShinySoundDetector(UnitTestDatabase& database){
    database.add<Test_ShinySoundDetectorClip>();
}



}
}
}
