/*  Video Pipeline Options
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_VideoPipeline_VideoPipelineOptions_H
#define PokemonAutomation_VideoPipeline_VideoPipelineOptions_H

#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/TimeDurationOption.h"
#include "Backends/CameraImplementations.h"

namespace PokemonAutomation{


class VideoPipelineOptions : public GroupOption{
public:
    VideoPipelineOptions()
        : GroupOption(
            "Video Pipeline",
            LockMode::LOCK_WHILE_RUNNING,
            GroupOption::EnableMode::ALWAYS_ENABLED,
            true,
            false
        )
        , SHOW_ALL_FPS(
            "<b>Show all FPS Options:</b><br>"
            "Show all video format/FPS combinations. This is hidden by default since Qt usually ignores the FPS.",
            LockMode::UNLOCK_WHILE_RUNNING,
            false
        )
        //  AIPlaysAll: the frame rate of the capture card (QFormatAggregator.cpp).
        //  On by default: no console sends more than 60, and 120 from an HD60 X
        //  doubled the work for at most 8 ms (an i5-9500T at 100%, pictures too
        //  late for AutoStory in Mt. Moon). Off: the fastest the card gives.
        , MAX_60_FPS(
            "<b>At most 60 fps from the capture card:</b><br>On unless you turn it off: no console sends more than 60 pictures a second. A card that gives more (an Elgato HD60 X gives 1080p at 120 fps) brings each picture in a little sooner, at most 8 ms, but the computer does twice the work. Untick this only on a fast computer with time to spare. It counts from the next start of the video.",
            LockMode::LOCK_WHILE_RUNNING,
            true
        )
        , AUTO_RESET_SECONDS(
            "<b>Video Auto-Reset:</b><br>"
            "Attempt to reset the video if this many seconds has elapsed since the last video frame (in order to fix issues with RDP disconnection, etc).<br>"
            "This option is not supported by all video frameworks. Set to a value of 0 to disable Auto-Reset.",
            LockMode::UNLOCK_WHILE_RUNNING,
#if defined(__linux__)
            0 // Default to disabled on linux, auto-resets briefly output black frames
#else
            5
#endif
        )
        , FORCE_FULL_COLOR_RANGE(
            "<b>Force Full Color Range:</b><br>"
            "Treat YUV frames as full range (0-255) instead of whatever the capture device "
            "reports. Many capture cards deliver full range YUV but do not say so, which makes "
            "saturated colors come out over-saturated and breaks color-based detection. "
            "Symptom: detectors never recognize a state even though the video looks fine. "
            "Only affects the frames sent to detection, not the on-screen preview.",
            LockMode::UNLOCK_WHILE_RUNNING,
            false
        )
        , USE_QT_YUV_CONVERSION(
            "<b>Use Qt's YUV Conversion:</b><br>"
            "Use Qt to convert captured frames to RGB, in place of our own conversion. "
            "On Linux, Qt can ignore the color range the frame declares and assume limited "
            "range, which over-saturates full range sources and breaks color-based detection. "
            "Qt's conversion is also slower. "
            "Only turn this on if our conversion misbehaves on your hardware.",
            LockMode::UNLOCK_WHILE_RUNNING,
            false
        )
        , VIDEO_BUFFER_CACHE_HALF_LIFE(
            "<b>Video Buffer Cache Half-Life:</b><br>"
            "How often the video frame buffer cache prunes each resolution's pool of frame "
            "buffers, keeping at most half of what it held (a 60-second half-life by "
            "default), and resets its caching-gate measurement window. Lower values give "
            "back the memory of resolutions that stopped being used sooner; higher values "
            "keep frame buffers warm for longer.",
            LockMode::UNLOCK_WHILE_RUNNING,
            "60 s"
        )
    {
        PA_ADD_OPTION(SHOW_ALL_FPS);
        PA_ADD_OPTION(VIDEO_BACKEND0);
        //  A key of its own since it is on by default: the settings of
        //  earlier builds saved "MAX_60_FPS": false, the old default.
        add_option(MAX_60_FPS, "MAX_60_FPS_DEFAULT_ON");

        PA_ADD_OPTION(AUTO_RESET_SECONDS);
        PA_ADD_OPTION(FORCE_FULL_COLOR_RANGE);
        PA_ADD_OPTION(USE_QT_YUV_CONVERSION);
        PA_ADD_OPTION(VIDEO_BUFFER_CACHE_HALF_LIFE);
    }

public:
    BooleanCheckBoxOption SHOW_ALL_FPS;
    VideoBackendOption VIDEO_BACKEND0;
    BooleanCheckBoxOption MAX_60_FPS;

    SimpleIntegerOption<uint8_t> AUTO_RESET_SECONDS;
    BooleanCheckBoxOption FORCE_FULL_COLOR_RANGE;
    BooleanCheckBoxOption USE_QT_YUV_CONVERSION;
    MicrosecondsOption VIDEO_BUFFER_CACHE_HALF_LIFE;
};



}
#endif
