/*  Shiny Sound Detector
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonLA_ShinySoundDetector_H
#define PokemonAutomation_PokemonLA_ShinySoundDetector_H

#include <optional>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonTools/Audio/AudioPerSpectrumDetectorBase.h"
#include "AIPlaysAll/AIPlaysAll_ShinyClip.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{


class ShinySoundDetector : public AudioPerSpectrumDetectorBase{
public:
    //  Warning: The callback will be called from the audio inference thread.
    ShinySoundDetector(Logger& logger, DetectedCallback detected_callback);
    //  AIPlaysAll: with a console, its video is kept for a clip of the shiny
    //  while this listens (AIPlaysAll_ShinyClip.h).
    ShinySoundDetector(VideoStream& stream, DetectedCallback detected_callback);

    // Implement AudioPerSpectrumDetectorBase::get_score_threshold()
    virtual float get_score_threshold() const override;

protected:
    // Implement AudioPerSpectrumDetectorBase::build_spectrogram_matcher()
    virtual std::unique_ptr<SpectrogramMatcher> build_spectrogram_matcher(size_t sample_rate) override;

private:
    std::optional<AIPlaysAll::ShinyClipScope> m_shiny_clip;
};




void add_tests_ShinySoundDetector(UnitTestDatabase& database);


}
}
}
#endif
