/*  AIPlaysAll FFmpeg: the FFmpeg libraries that Qt Multimedia brings along
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  avcodec-63.dll, avformat-63.dll, avutil-61.dll, swscale-10.dll and
 *  swresample-7.dll come with Qt Multimedia (FFmpeg 9.0, LGPL), next to the
 *  program on Windows and in the package on Linux and macOS. AIPlaysAll uses
 *  them for the stream to Twitch without OBS (AIPlaysAll_DirectStream) and
 *  to unpack the live picture of the phone (AIPlaysAll_PhoneH264). Only the
 *  headers are in the source (3rdParty/FFmpeg-9.0); the libraries are loaded
 *  the first time they are needed (QLibrary), so a program without them only
 *  says so.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_FFmpeg_H
#define PokemonAutomation_AIPlaysAll_FFmpeg_H

#include <QLibrary>
#include <QString>

//  FFmpeg 9.0 (the headers of 3rdParty/FFmpeg-9.0).
#if defined(_MSC_VER)
#pragma warning(push, 0)
#endif
extern "C"{
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/dict.h>
#include <libavutil/error.h>
#include <libavutil/frame.h>
#include <libavutil/hwcontext.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{


//  The functions that AIPlaysAll takes from the libraries.
#define AIPA_FFMPEG_FUNCTIONS(X)                        \
    X(avutil,       avutil_version)                     \
    X(avutil,       av_frame_alloc)                     \
    X(avutil,       av_frame_free)                      \
    X(avutil,       av_frame_get_buffer)                \
    X(avutil,       av_frame_make_writable)             \
    X(avutil,       av_frame_copy)                      \
    X(avutil,       av_dict_set)                        \
    X(avutil,       av_dict_free)                       \
    X(avutil,       av_strerror)                        \
    X(avutil,       av_channel_layout_default)          \
    X(avutil,       av_channel_layout_uninit)           \
    X(avutil,       av_mallocz)                         \
    X(avutil,       av_frame_unref)                     \
    X(avutil,       av_buffer_ref)                      \
    X(avutil,       av_buffer_unref)                    \
    X(avutil,       av_hwdevice_ctx_create)             \
    X(avutil,       av_hwframe_ctx_alloc)               \
    X(avutil,       av_hwframe_ctx_init)                \
    X(avutil,       av_hwframe_get_buffer)              \
    X(avutil,       av_hwframe_transfer_data)           \
    X(avutil,       av_frame_copy_props)                \
    X(avcodec,      avcodec_version)                    \
    X(avcodec,      avcodec_find_encoder_by_name)       \
    X(avcodec,      avcodec_find_encoder)               \
    X(avcodec,      avcodec_alloc_context3)             \
    X(avcodec,      avcodec_free_context)               \
    X(avcodec,      avcodec_open2)                      \
    X(avcodec,      avcodec_send_frame)                 \
    X(avcodec,      avcodec_receive_packet)             \
    X(avcodec,      avcodec_parameters_alloc)           \
    X(avcodec,      avcodec_parameters_copy)            \
    X(avcodec,      avcodec_parameters_free)            \
    X(avcodec,      avcodec_parameters_from_context)    \
    X(avcodec,      av_packet_alloc)                    \
    X(avcodec,      av_packet_free)                     \
    X(avcodec,      av_packet_clone)                    \
    X(avcodec,      av_packet_rescale_ts)               \
    X(avcodec,      avcodec_find_decoder)               \
    X(avcodec,      avcodec_send_packet)                \
    X(avcodec,      avcodec_receive_frame)              \
    X(avcodec,      avcodec_get_hw_frames_parameters)   \
    X(avcodec,      av_new_packet)                      \
    X(avcodec,      av_packet_unref)                    \
    X(avformat,     avformat_version)                   \
    X(avformat,     avformat_network_init)              \
    X(avformat,     avformat_alloc_output_context2)     \
    X(avformat,     avformat_new_stream)                \
    X(avformat,     avformat_free_context)              \
    X(avformat,     avformat_write_header)              \
    X(avformat,     av_interleaved_write_frame)         \
    X(avformat,     av_write_trailer)                   \
    X(avformat,     avio_open2)                         \
    X(avformat,     avio_closep)                        \
    X(avformat,     avformat_open_input)                \
    X(avformat,     avformat_find_stream_info)          \
    X(avformat,     avformat_close_input)               \
    X(swscale,      sws_getCachedContext)               \
    X(swscale,      sws_scale)                          \
    X(swscale,      sws_freeContext)                    \
    X(swscale,      sws_setColorspaceDetails)           \
    X(swscale,      sws_getCoefficients)                \
    X(swresample,   swr_alloc_set_opts2)                \
    X(swresample,   swr_init)                           \
    X(swresample,   swr_convert)                        \
    X(swresample,   swr_free)

struct FFmpegLibrary{
    QLibrary avutil;
    QLibrary avcodec;
    QLibrary avformat;
    QLibrary swscale;
    QLibrary swresample;

#define AIPA_FFMPEG_POINTER(library, name) decltype(&::name) name = nullptr;
    AIPA_FFMPEG_FUNCTIONS(AIPA_FFMPEG_POINTER)
#undef AIPA_FFMPEG_POINTER

    bool ok = false;
    QString error;      //  English
    QString version;
};

//  Loaded once, the first time (from any thread); never unloaded. "ok" false:
//  "error" says why (a library missing, or of another version).
const FFmpegLibrary& ffmpeg_library();

//  What an error code of FFmpeg means, in its own words.
QString ffmpeg_error_text(int code);


}
}
#endif
