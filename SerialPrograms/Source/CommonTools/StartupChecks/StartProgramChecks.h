/*  Start Program Checks
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_CommonTools_StartProgramChecks_H
#define PokemonAutomation_CommonTools_StartProgramChecks_H

//#include <set>
#include <chrono>
#include "CommonFramework/Globals.h"

namespace PokemonAutomation{
    class Logger;
    class VideoStream;
    class AbstractController;
namespace StartProgramChecks{



void check_feedback(VideoStream& stream, FeedbackType feedback);
//  AIPlaysAll: "wait_for_picture": how long a picture that is black all over
//  gets to show something, before the program is stopped for it.
void check_border(
    VideoStream& stream,
    std::chrono::milliseconds wait_for_picture = std::chrono::milliseconds(3000)
);

void check_performance_class_wired_or_wireless(AbstractController& controller);



}
}
#endif
