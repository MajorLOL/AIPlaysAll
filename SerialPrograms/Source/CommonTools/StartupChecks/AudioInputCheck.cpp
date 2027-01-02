/*  Audio Input Check
 *
 *  AIPlaysAll: see the header.
 *
 */

#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Time.h"
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "CommonFramework/AudioPipeline/AudioFeed.h"
#include "CommonFramework/AudioPipeline/AudioSession.h"
#include "AudioInputCheck.h"

namespace PokemonAutomation{


std::string no_audio_message(){
    return
        "This program listens to the game, but no sound comes in. "
        "Under \"Everything on one page\", choose the sound of the capture card as \"Audio Input\" "
        "(if it is already chosen, press \"Reset Audio\"), "
        "and check that the console sends its sound over HDMI. "
        "If all of that is right, check that Windows or macOS lets this program use the microphone "
        "(the sound of a capture card counts as one).";
}

bool audio_input_is_none(const AudioFeed& audio){
    const AudioSession* session = dynamic_cast<const AudioSession*>(&audio);
    if (session == nullptr){
        return false;
    }
    const std::shared_ptr<const AudioSourceDescriptor> source = session->input_source();
    return source == nullptr || source->type == AudioSourceType::None;
}

bool wait_for_audio(
    AudioFeed& audio, CancellableScope& scope,
    std::chrono::milliseconds timeout
){
    //  The newest spectrum can be an old one: they are kept when an audio input
    //  stops by itself. Only one that is newer shows that audio comes in now.
    const std::vector<AudioSpectrum> before = audio.spectrums_latest(1);
    const WallClock deadline = current_time() + timeout;
    while (true){
        const std::vector<AudioSpectrum> latest = audio.spectrums_latest(1);
        if (!latest.empty() && (before.empty() || latest[0].stamp != before[0].stamp)){
            return true;
        }
        if (current_time() >= deadline){
            return false;
        }
        scope.wait_for(std::chrono::milliseconds(20));
    }
}

void assert_audio_input(
    Logger& logger, AudioFeed& audio, CancellableScope& scope,
    const std::string& extra,
    std::chrono::milliseconds timeout
){
    if (!audio_input_is_none(audio)){
        if (wait_for_audio(audio, scope, std::chrono::milliseconds(500))){
            return;
        }
        logger.log("No sound comes in yet. Waiting for it...", COLOR_ORANGE);
        //  The longer an audio input gives nothing, the less often it is reset.
        //  Start over, so that it is tried again while this waits.
        AudioSession* session = dynamic_cast<AudioSession*>(&audio);
        if (session != nullptr){
            session->restart_watchdog_backoff();
        }
        if (wait_for_audio(audio, scope, timeout)){
            logger.log("The sound comes in now.", COLOR_BLUE);
            return;
        }
    }
    throw UserSetupError(logger, no_audio_message() + (extra.empty() ? "" : " " + extra));
}

void warn_if_no_audio_input(
    Logger& logger, AudioFeed& audio, CancellableScope& scope,
    const std::string& consequence,
    std::chrono::milliseconds timeout
){
    if (!audio_input_is_none(audio) && wait_for_audio(audio, scope, timeout)){
        return;
    }
    logger.log(
        "No sound comes in: " + consequence + " The program goes on without it. "
        "To let it hear the game, choose the sound of the capture card as \"Audio Input\" under \"Everything on one page\".",
        COLOR_RED
    );
}




namespace{

//  An audio feed whose newest spectrum is made up.
class TestAudioFeed : public AudioFeed{
public:
    //  old_spectrum: there is one from before.
    //  starts_after: new ones come in from this look on (never: SIZE_MAX).
    TestAudioFeed(bool old_spectrum, size_t starts_after)
        : m_old_spectrum(old_spectrum)
        , m_starts_after(starts_after)
    {}
    virtual void reset() override{}
    virtual std::vector<AudioSpectrum> spectrums_since(uint64_t) override{ return {}; }
    virtual std::vector<AudioSpectrum> spectrums_latest(size_t) override{
        const size_t look = m_looks++;
        std::vector<AudioSpectrum> ret;
        if (look >= m_starts_after){
            ret.push_back(AudioSpectrum(100 + look, 48000, nullptr));
        }else if (m_old_spectrum){
            ret.push_back(AudioSpectrum(7, 48000, nullptr));
        }
        return ret;
    }
    virtual void add_overlay(uint64_t, size_t, Color) override{}

private:
    const bool m_old_spectrum;
    const size_t m_starts_after;
    size_t m_looks = 0;
};

class Test_AudioInputCheck : public UnitTest{
public:
    Test_AudioInputCheck()
        : UnitTest("CommonTools/StartupChecks/AudioInputCheck")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const std::chrono::milliseconds SHORT_WAIT(100);
        const std::chrono::milliseconds LONG_WAIT(20000);
        {
            TestAudioFeed live(true, 0);
            if (!wait_for_audio(live, scope, SHORT_WAIT)){
                return "audio that comes in was not seen";
            }
        }
        {
            TestAudioFeed first(false, 1);
            if (!wait_for_audio(first, scope, SHORT_WAIT)){
                return "the very first audio was not seen";
            }
        }
        {
            TestAudioFeed nothing(false, SIZE_MAX);
            if (wait_for_audio(nothing, scope, SHORT_WAIT)){
                return "no audio at all was taken for audio";
            }
        }
        {
            TestAudioFeed stopped(true, SIZE_MAX);
            if (wait_for_audio(stopped, scope, SHORT_WAIT)){
                return "audio from before the input stopped was taken for new audio";
            }
        }
        {
            //  More looks than the first half second has.
            TestAudioFeed late(true, 40);
            assert_audio_input(logger, late, scope, "", LONG_WAIT);
        }
        {
            TestAudioFeed nothing(false, SIZE_MAX);
            bool stopped = false;
            try{
                assert_audio_input(logger, nothing, scope, "Something extra.", SHORT_WAIT);
            }catch (UserSetupError& e){
                stopped = e.message().ends_with("Something extra.");
            }
            if (!stopped){
                return "no audio did not stop the program";
            }
        }
        {
            TestAudioFeed nothing(false, SIZE_MAX);
            warn_if_no_audio_input(logger, nothing, scope, "nothing is heard.", SHORT_WAIT);
        }
        return true;
    }
};

}

void add_tests_AudioInputCheck(UnitTestDatabase& database){
    database.add<Test_AudioInputCheck>();
}




}
