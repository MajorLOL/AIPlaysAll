/*  Start Program Checks
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <chrono>
#include <thread>
#include "Common/Cpp/Exceptions.h"
//#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "CommonTools/VisualDetectors/BlackBorderDetector.h"
#include "Controllers/ControllerTypes.h"
#include "Controllers/Controller.h"
#include "AIPlaysAll/AIPlaysAll_CaptureCards.h"
#include "AIPlaysAll/AIPlaysAll_CardClaim.h"
#include "AudioInputCheck.h"
#include "StartProgramChecks.h"

namespace PokemonAutomation{
namespace StartProgramChecks{


void check_feedback(VideoStream& stream, FeedbackType feedback){
    if (feedback == FeedbackType::NONE){
        return;
    }
    //  AIPlaysAll: a program that says it uses sound, with no audio input at
    //  all. Only said, not a stop: not every such program listens (Auto Story
    //  and Claim Mystery Gift of Scarlet/Violet do not), and those that need
    //  the sound stop by themselves.
    if (feedback == FeedbackType::VIDEO_AUDIO && audio_input_is_none(stream.audio())){
        stream.log_warning(
            "\"Audio Input\" on the program's page is \"(none)\": this program may need the sound of the game. "
            "Choose the sound of the capture card there.",
            COLOR_RED
        );
    }
    VideoSnapshot screen = stream.video().snapshot();
    //  AIPlaysAll: a program that is started at once (a double-click in the
    //  list) asks for the picture while the capture card has only just been
    //  opened (~0.1 s after "Starting Camera"). Give it up to 3 seconds for
    //  its first picture before saying there is no video.
    for (int c = 0; !screen && c < 60; c++){
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        screen = stream.video().snapshot();
    }
    if (screen){
        return;
    }
    if (feedback == FeedbackType::REQUIRED || feedback == FeedbackType::VIDEO_AUDIO){
        //  AIPlaysAll: the card of this installation is not connected (the
        //  program took no other one, VideoSession.cpp): say which.
        const std::string missing = AIPlaysAll::missing_card_text(stream.video());
        if (!missing.empty()){
            throw UserSetupError(stream.logger(), missing);
        }
        //  AIPlaysAll: the card is open in another installation (the program
        //  did not open it): say where, not only that there is no video.
        const QString in_use = AIPlaysAll::CardClaim::recently_refused();
        if (!in_use.isEmpty()){
            throw UserSetupError(stream.logger(), in_use.toStdString());
        }
        throw UserSetupError(
            stream.logger(),
            "This program requires video feedback. Please make sure the video is working."
        );
    }
}

void check_border(VideoStream& stream){
    BlackBorderDetector detector;
    VideoOverlaySet set(stream.overlay());
    detector.make_overlays(set);
    VideoSnapshot screen = stream.video().snapshot();
    if (!detector.detect(screen)){
        return;
    }
    throw UserSetupError(
        stream.logger(),
        "Black border detected! Please set your screen size to 100% in the TV Settings on your Nintendo Switch."
    );
}



void check_performance_class_wired_or_wireless(AbstractController& controller){
    switch (controller.performance_class()){
    case ControllerPerformanceClass::SerialPABotBase_Wired:
    case ControllerPerformanceClass::SerialPABotBase_Wireless:
        return;
    default:
        throw UserSetupError(
            controller.logger(),
            "Incompatible Controller:\n\n"
            "This program requires a controller with performance class \"Wired\" or \"Wireless\".\n\n"
            "If you are using sys-botbase 2, please upgrade to sys-botbase 3."
        );
    }
}



}
}
