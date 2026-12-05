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
    {
        PA_ADD_OPTION(SHOW_ALL_FPS);
        PA_ADD_OPTION(VIDEO_BACKEND0);
        //  A key of its own since it is on by default: the settings of
        //  earlier builds saved "MAX_60_FPS": false, the old default.
        add_option(MAX_60_FPS, "MAX_60_FPS_DEFAULT_ON");

        PA_ADD_OPTION(AUTO_RESET_SECONDS);
    }

public:
    BooleanCheckBoxOption SHOW_ALL_FPS;
    VideoBackendOption VIDEO_BACKEND0;
    BooleanCheckBoxOption MAX_60_FPS;

    SimpleIntegerOption<uint8_t> AUTO_RESET_SECONDS;
};



}
#endif
