/*  Start Program Checks
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <chrono>
#include <thread>
#include <utility>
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
#include "AIPlaysAll/AIPlaysAll_ControllerRoute.h"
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
            "\"Audio Input\" under \"Everything on one page\" is \"(none)\": this program may need the sound of the game. "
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

void check_border(VideoStream& stream, std::chrono::milliseconds wait_for_picture){
    BlackBorderDetector detector;
    VideoOverlaySet set(stream.overlay());
    detector.make_overlays(set);
    VideoSnapshot screen = stream.video().snapshot();
    if (!detector.detect(screen)){
        return;
    }
    //  AIPlaysAll: a picture that is black all over is not a TV size below 100%.
    //  A game that fades to black, or a card that was only just opened, shows
    //  something soon: wait for it. The wait ends at a picture without a black
    //  border, because in a fade the edges stay dark for longer.
    //  When it stays black the program stops, as it always did, also one that
    //  can do without video (FeedbackType::OPTIONAL_): with a video that gives
    //  frames it does look at them, and nothing it waits for ever shows.
    //  A scene or a menu of the game with black edges is no TV size below 100%
    //  either. It gets a shorter look, and is no reason to stop.
    if (!is_screen_size_border(screen)){
        bool black = is_black_all_over(screen);
        stream.log(
            black
                ? "The picture is black all over. Waiting a moment for something to show..."
                : "The edges of the picture are black. Looking again for a moment...",
            COLOR_ORANGE
        );
        const auto start = std::chrono::steady_clock::now();
        while (std::chrono::steady_clock::now() - start < (black ? wait_for_picture : wait_for_picture / 3)){
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            VideoSnapshot next = stream.video().snapshot();
            if (!next){
                continue;
            }
            if (!detector.detect(next)){
                stream.log("There is a picture now.", COLOR_BLUE);
                return;
            }
            screen = std::move(next);
            black = is_black_all_over(screen);
        }
        if (black){
            throw UserSetupError(
                stream.logger(),
                "The picture is black all over: the program cannot see the game.\n\n"
                "1. Is the console on and awake? A Switch only gives a picture from its dock, "
                "and the dock only with Nintendo's own power adapter.\n"
                "2. Check the HDMI cable, from the HDMI OUT of the dock or console to the input of the capture card.\n"
                "3. Close other programs that use the capture card (OBS, Discord, the Camera app).\n"
                "4. On a PlayStation 4 or 5, turn off HDCP in the settings of the console.\n\n"
                "Start the program again once the video shows the game."
            );
        }
        if (!is_screen_size_border(screen)){
            stream.log_warning(
                "The edges of the picture are black, but not the way a screen size below 100% makes them: "
                "taken for a dark scene of the game. If the video has a black frame around the picture, "
                "set your screen size to 100% in the TV Settings on your Nintendo Switch."
            );
            return;
        }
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
        //  AIPlaysAll: the other controller that is neither.
        if (AIPlaysAll::controller_route(controller) == "raspberry-pi"){
            throw UserSetupError(
                controller.logger(),
                "Incompatible Controller:\n\n"
                "This program needs precise timing, and nobody has measured yet whether a Raspberry Pi (NXBT) is precise enough. "
                "Use a board for this program, like an ESP32 or a Pico W."
            );
        }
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
