/*  Audio Session
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/Logging/AbstractLogger.h"
#include "CommonFramework/GlobalServices.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "Backends/AudioPassthroughPairQtThread.h"
#include "Sources/AudioSource_Null.h"
#include "Sources/AudioSource_Device.h"
#include "AudioPipelineOptions.h"
#include "AIPlaysAll/AIPlaysAll_CaptureCards.h"
#include "AIPlaysAll/AIPlaysAll_Instances.h"
#include "AudioSession.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{






void AudioSession::add_state_listener(StateListener& listener){
    m_listeners.add(listener);
}
void AudioSession::remove_state_listener(StateListener& listener){
    m_listeners.remove(listener);
}
void AudioSession::add_working_stream_listener(
    const AudioFormat& format, WorkingAudioStreamListener& listener
){
    m_devices->add_listener(format, listener);
}
void AudioSession::remove_working_stream_listener(WorkingAudioStreamListener& listener){
    m_devices->remove_listener(listener);
}
void AudioSession::add_spectrum_listener(AudioSpectrumHolder::Listener& listener){
    m_spectrum_holder.add_listener(listener);
}
void AudioSession::remove_spectrum_listener(AudioSpectrumHolder::Listener& listener){
    m_spectrum_holder.remove_listener(listener);
}



//  AIPlaysAll: a program whose audio input was never chosen (none, and no
//  device in its saved settings, as on a new computer) takes the sound of the
//  setup page's capture card. So does one whose saved input is a device that
//  is not connected now: Windows gives the same capture card another id in
//  another USB port or after a driver update, and the old id then failed
//  every 5 seconds for the whole run ("No audio detected", "The saved audio
//  input is not connected"). Null: keep what there is.
static std::shared_ptr<const AudioSourceDescriptor> setup_card_audio(Logger& logger, const AudioOption& option){
    const std::shared_ptr<const AudioSourceDescriptor> source = option.input_source();
    bool missing = false;
    if (source && source->type == AudioSourceType::Device){
        missing = !static_cast<const AudioSourceDescriptor_Device&>(*source).device_info();
        if (!missing){
            return nullptr;
        }
    }else if (source && source->type != AudioSourceType::None){
        return nullptr;
    }else if (option.m_none_chosen){
        //  "None" was picked by hand: keep that.
        return nullptr;
    }
    if (AIPlaysAll::keep_off_devices()){
        AIPlaysAll::log_kept_off("the sound of the capture card");
        return nullptr;
    }
    const std::string id = AIPlaysAll::setup_card_audio_id();
    if (id.empty()){
        return nullptr;
    }
    std::shared_ptr<AudioSourceDescriptor_Device> device = std::make_shared<AudioSourceDescriptor_Device>(id);
    if (!device->device_info()){
        return nullptr;
    }
    if (missing){
        logger.log(
            "Audio input: the saved one is not connected (another id for the same card, or unplugged), "
            "so it takes the sound of the setup page's card: " + device->display_name(),
            COLOR_BLUE
        );
    }else{
        logger.log("Audio input: none was chosen for this program, so it takes the sound of the setup page's card: " + device->display_name(), COLOR_BLUE);
    }
    return device;
}


//  AIPlaysAll: the saved input is the sound of the setup page's card, or was
//  until another card was picked there. Then it is dropped, and setup_card_audio()
//  gives the sound of that other card: the picture is of that one too
//  (follows_setup_page() in VideoSession.cpp).
static void follow_setup_card(AudioOption& option){
    const std::shared_ptr<const AudioSourceDescriptor> source = option.input_source();
    if (!option.m_one_console || !source || source->type != AudioSourceType::Device || AIPlaysAll::setup_choices_off()){
        return;
    }
    const AudioDeviceInfo& saved = static_cast<const AudioSourceDescriptor_Device&>(*source).device_info();
    if (!saved){
        return;
    }
    if (saved.device_name() == AIPlaysAll::setup_card_audio_id()){
        option.m_setup_card = true;
    }else if (option.m_setup_card || AIPlaysAll::is_earlier_card_audio(saved.device_name())){
        option.set_input(std::make_shared<const AudioSourceDescriptor_Null>());
    }
}


AudioSession::AudioSession(Logger& logger, AudioOption& option)
     : m_logger(logger)
     , m_option(option)
     , m_devices(new AudioPassthroughPairQtThread(logger))
{
    follow_setup_card(m_option);
    if (std::shared_ptr<const AudioSourceDescriptor> device = setup_card_audio(logger, m_option)){
        m_option.set_input(device);
        m_option.m_setup_card = true;
        m_option.m_input_choice = AudioInputChoice();
        device->sanitize_desired_format(m_logger, m_option.m_input_choice);
    }
    AudioSession::reset();
    m_devices->add_listener(*this);

    uint8_t watchdog_timeout = GlobalSettings::instance().AUDIO_PIPELINE->AUTO_RESET_SECONDS;
    if (watchdog_timeout != 0){
        global_watchdog().add(*this, std::chrono::seconds(watchdog_timeout));
    }
}
AudioSession::~AudioSession(){
    global_watchdog().remove(*this);
    m_devices->remove_listener(*this);
}


void AudioSession::save(AudioOption& option) const{
    std::lock_guard<Mutex> lg(m_lock);
    option = m_option;
}
void AudioSession::load(const AudioOption& option){
    std::shared_ptr<const AudioSourceDescriptor> input_source;
    AudioInputChoice input_choice;
    AudioDeviceInfo output_device;
    double volume;
    AudioOption::AudioDisplayType display_type;
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_watchdog_misses.store(0, std::memory_order_relaxed);
        signal_pre_input_change();

        m_option = option;
        follow_setup_card(m_option);
        if (std::shared_ptr<const AudioSourceDescriptor> device = setup_card_audio(m_logger, m_option)){
            m_option.set_input(device);
            m_option.m_setup_card = true;
            m_option.m_input_choice = AudioInputChoice();
        }

        if (sanitize_choice()){
            m_devices->set_audio_source(
                m_option.m_input_source,
                m_option.m_input_choice
            );
        }else{
            m_devices->clear_audio_source();
        }

        m_devices->set_audio_sink(m_option.m_output_device, m_option.m_volume);

        //  Snapshot the values for the listeners below. They run outside of the
        //  lock, so they must not read m_option directly. This is why load()
        //  does not use signal_post_input_change()/signal_post_output_change().
        input_source = m_option.m_input_source;
        input_choice = m_option.m_input_choice;
        output_device = m_option.m_output_device;
        volume = m_option.m_volume;
        display_type = m_option.m_display_type;
    }

    m_listeners.run_method(&StateListener::post_input_change, input_source, input_choice);
    m_listeners.run_method(&StateListener::post_output_change, output_device);
    m_listeners.run_method(&StateListener::post_volume_change, volume);
    m_listeners.run_method(&StateListener::post_display_change, display_type);
}
std::shared_ptr<const AudioSourceDescriptor> AudioSession::input_source() const{
    std::lock_guard<Mutex> lg(m_lock);
    return m_option.input_source();
}
AudioInputChoice AudioSession::input_choice() const{
    std::lock_guard<Mutex> lg(m_lock);
    return m_option.m_input_choice;
}
AudioDeviceInfo AudioSession::output_device() const{
    std::lock_guard<Mutex> lg(m_lock);
    return m_option.m_output_device;
}
double AudioSession::output_volume() const{
    std::lock_guard<Mutex> lg(m_lock);
    return m_option.m_volume;
}
AudioOption::AudioDisplayType AudioSession::display_type() const{
    std::lock_guard<Mutex> lg(m_lock);
    return m_option.m_display_type;
}


void AudioSession::clear_audio_input(){
    set_audio_input(std::make_unique<AudioSourceDescriptor_Null>());
}
void AudioSession::set_audio_input(const std::shared_ptr<const AudioSourceDescriptor>& source){
    std::lock_guard<Mutex> lg(m_lock);
    m_logger.log("Setting audio input to: " + source->display_name());
    m_watchdog_misses.store(0, std::memory_order_relaxed);
    signal_pre_input_change();

//    cout << "set_audio_input(): " << (int)source->type << endl;

    m_option.set_input(source);
    m_option.m_input_source = source;
    //  AIPlaysAll: only the dropdown comes here, so this is a choice by hand.
    m_option.m_none_chosen = source->type == AudioSourceType::None;
    m_option.m_setup_card = false;
    m_option.m_input_choice = AudioInputChoice();

    if (source->sanitize_desired_format(m_logger, m_option.m_input_choice)){
        m_devices->set_audio_source(source, m_option.m_input_choice);
    }else{
        m_devices->clear_audio_source();
    }

    signal_post_input_change();

    //  We need to do this at the end.
    //  The previous line "signal_post_input_change()" is what will shut off the
    //  audio stream. If we clear the history before that, a race condition can
    //  add another spectrum to the history before the stream actually stops.
    //  When this happens, we will be left with a non-empty history which will
    //  be displayed as a non-moving freq-bars or spectrum instead of black.
    m_spectrum_holder.clear();
}
void AudioSession::set_input_choice(const AudioInputChoice& choice){
    std::lock_guard<Mutex> lg(m_lock);
    m_watchdog_misses.store(0, std::memory_order_relaxed);
    signal_pre_input_change();
    m_option.m_input_choice = choice;
    if (sanitize_choice()){
        m_devices->set_audio_source(
            m_option.m_input_source,
            m_option.m_input_choice
        );
    }else{
        m_devices->clear_audio_source();
    }
    signal_post_input_change();
}
void AudioSession::clear_audio_output(){
    std::lock_guard<Mutex> lg(m_lock);
    m_logger.log("Clearing audio output...");
    m_devices->clear_audio_sink();
    m_option.m_output_device = AudioDeviceInfo();
    signal_post_output_change();
}
void AudioSession::set_audio_output(AudioDeviceInfo info){
    std::lock_guard<Mutex> lg(m_lock);
    m_logger.log("Setting audio output to: " + info.display_name());
    m_devices->set_audio_sink(info, m_option.m_volume);
    m_option.m_output_device = std::move(info);
    signal_post_output_change();
}
void AudioSession::set_volume(double volume){
    {
        std::lock_guard<Mutex> lg(m_lock);
        if (m_option.m_volume == volume){
            return;
        }
        m_devices->set_sink_volume(volume);
        m_option.m_volume = volume;
    }
    m_listeners.run_method(&StateListener::post_volume_change, volume);
}
void AudioSession::set_display(AudioOption::AudioDisplayType display){
    {
        std::lock_guard<Mutex> lg(m_lock);
        if (m_option.m_display_type == display){
            return;
        }
        m_option.m_display_type = display;
    }
    m_listeners.run_method(&StateListener::post_display_change, display);
}

//  The helpers below read m_option, so the caller must hold m_lock.
bool AudioSession::sanitize_choice(){
    return m_option.m_input_source &&
        m_option.m_input_source->sanitize_desired_format(m_logger, m_option.m_input_choice);
}
void AudioSession::signal_pre_input_change(){
    m_listeners.run_method(&StateListener::pre_input_change);
}
void AudioSession::signal_post_input_change(){
    m_listeners.run_method(
        &StateListener::post_input_change,
        m_option.m_input_source,
        m_option.m_input_choice
    );
}
void AudioSession::signal_post_output_change(){
    m_listeners.run_method(&StateListener::post_output_change, m_option.output_device());
}



void AudioSession::reset(){
    std::lock_guard<Mutex> lg(m_lock);
    m_logger.log("AudioSession::reset()");
    //  A saved device that was not connected when the settings were loaded
    //  keeps only its name. Look for it again: it may be plugged in now.
    if (m_option.m_input_source != nullptr && m_option.m_input_source->type == AudioSourceType::Device){
        const AudioDeviceInfo& info = static_cast<const AudioSourceDescriptor_Device&>(*m_option.m_input_source).device_info();
        if (!info && !info.device_name().empty()){
            //  A fresh descriptor: they are not changed once made (upstream #2127).
            m_option.set_input(AudioSourceDescriptor::from_json(AudioSourceType::Device, m_option.m_input_source->to_json()));
            if (static_cast<const AudioSourceDescriptor_Device&>(*m_option.m_input_source).device_info()){
                m_logger.log("The saved audio input is connected again.");
                m_option.m_input_source->sanitize_desired_format(m_logger, m_option.m_input_choice);
            }
        }
    }
    //  AIPlaysAll: still not there, while the setup page's card has sound.
    if (std::shared_ptr<const AudioSourceDescriptor> device = setup_card_audio(m_logger, m_option)){
        m_option.set_input(device);
        m_option.m_setup_card = true;
        m_option.m_input_choice = AudioInputChoice();
        device->sanitize_desired_format(m_logger, m_option.m_input_choice);
    }
    if (!m_option.m_output_device && !m_option.m_output_device.device_name().empty()){
        AudioDeviceInfo output(m_option.m_output_device.device_name());
        if (output){
            m_logger.log("The saved audio output is connected again.");
        }
        m_option.m_output_device = std::move(output);
    }
    signal_pre_input_change();
    m_devices->reset(
        m_option.m_input_source,
        m_option.m_input_choice,
        m_option.m_output_device, m_option.m_volume
    );
    signal_post_input_change();
}
std::vector<AudioSpectrum> AudioSession::spectrums_since(uint64_t starting_seqnum){
    return m_spectrum_holder.spectrums_since(starting_seqnum);
}
std::vector<AudioSpectrum> AudioSession::spectrums_latest(size_t num_last_spectrums){
    return m_spectrum_holder.spectrums_latest(num_last_spectrums);
}
void AudioSession::add_overlay(uint64_t starting_seqnum, size_t end_seqnum, Color color){
    m_spectrum_holder.add_overlay(starting_seqnum, end_seqnum, color);
}


void AudioSession::on_fft(size_t sample_rate, std::shared_ptr<const AlignedVector<float>> fft_output){
    //  AIPlaysAll: Silence comes here too. Only a source that gives no samples
    //  at all does not.
    if (m_watchdog_misses.load(std::memory_order_relaxed) != 0){
        m_watchdog_misses.store(0, std::memory_order_relaxed);
    }
    m_spectrum_holder.push_spectrum(sample_rate, std::move(fft_output));
    global_watchdog().delay(*this);
}
void AudioSession::on_watchdog_timeout(){
//    m_logger.log("AudioSession::on_watchdog_timeout()", COLOR_RED);
    //  This runs on the watchdog thread, so m_option must be read under m_lock.
    //  (reset() takes the lock itself, so the check is in its own scope.)
    {
        std::lock_guard<Mutex> lg(m_lock);
        if (m_option.m_input_source == nullptr ||
            m_option.m_input_source->type == AudioSourceType::None
        ){
            return;
        }
    }

    uint8_t watchdog_timeout = GlobalSettings::instance().AUDIO_PIPELINE->AUTO_RESET_SECONDS;
    if (watchdog_timeout == 0){
        m_logger.log("No audio detected for " + std::to_string(watchdog_timeout) + " seconds...", COLOR_RED);
        return;
    }

    //  AIPlaysAll: Back off while the sound stays away, as the video does.
    uint32_t misses = m_watchdog_misses.fetch_add(1, std::memory_order_relaxed) + 1;
    if (!watchdog_should_reset(misses)){
        return;
    }

    m_logger.log(
        "No audio detected for " + std::to_string((uint64_t)misses * watchdog_timeout) + " seconds...",
        COLOR_RED
    );
    m_logger.log("Resetting the audio...", COLOR_GREEN);
    reset();
}








}
