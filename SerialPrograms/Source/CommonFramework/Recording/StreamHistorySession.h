/*  Stream History Session
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Capture the last X seconds of audio and video.
 *  AIPlaysAll: of the video only (StreamHistoryTracker::on_samples()).
 *
 */

#ifndef PokemonAutomation_StreamHistorySession_H
#define PokemonAutomation_StreamHistorySession_H

#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/Containers/Pimpl.h"
#include "Kernels/AudioPipeline/Kernels_AudioPipeline.h"
#include "CommonFramework/AudioPipeline/AudioSession.h"
#include "CommonFramework/VideoPipeline/VideoSession.h"

namespace PokemonAutomation{


class StreamHistorySession
    : public Kernels::AudioPipeline::WorkingAudioStreamListener
    , public VideoFrameListener
    , public AudioSession::StateListener
    , public VideoSession::StateListener
{
public:
    ~StreamHistorySession();
    StreamHistorySession(Logger& logger);
    //  "device" / "format" are the audio session's active input state:
    //  the tracker's shape and the working-stream attach shape are derived
    //  from the resolved input choice (invalid when there is no device
    //  input, i.e. file input or no input at all).
    void start(const AudioInputChoice& choice, bool has_video);
    bool save(const std::string& filename) const;

    //  AIPlaysAll: a program that can meet a shiny wants a clip of it. While
    //  add_clip_user() was called more often than remove_clip_user(), the last
    //  seconds are kept at a rate that is enough for one (AIPlaysAll_ClipRate.h).
    //  Not to be called by itself: ShinyClipScope (AIPlaysAll_ShinyClip.h) does.
    //  Const as save(): the programs only have the history that way. A history
    //  that is switched off stays off.
    void add_clip_user() const;
    void remove_clip_user() const;
    size_t clip_users() const;
    //  AIPlaysAll: those last seconds as a video within "max_bytes".
    bool save_clip(const std::string& filename, uint64_t max_bytes) const;

    //  The audio session this session's working-stream listener attaches to
    //  (set before start(); used to re-attach on input changes).
    void set_audio_session(AudioSession& session);

public:
    //  Working stream, delivered in the shape requested at attach time
    //  (the active preset's physical shape), split (planar) channels.
    virtual void push_samples(size_t samples, size_t stride, const float* data) override;
    virtual void on_frame(std::shared_ptr<const VideoFrame> frame) override;

public:
    virtual void pre_input_change() override;
    virtual void post_input_change(
        const std::shared_ptr<const AudioSourceDescriptor>& source,
        const AudioInputChoice& choice
    ) override;

    virtual void pre_shutdown() override;
    virtual void post_shutdown() override;
    virtual void post_startup(VideoSource* source) override;
    virtual void pre_resolution_change(Resolution resolution) override;
    virtual void post_resolution_change(Resolution resolution) override;

private:
    void clear();
    void initialize();

    //  Attaches this session to the audio session's working stream at the
    //  active preset's physical shape (removing any prior attach first).
    //  Must be called with no locks held.
    void attach_working_listener();

private:
    struct Data;
    Pimpl<Data> m_data;
};



}
#endif
