/*  BDSP AutoStory - Hall of Fame
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Not seen on a console yet: that the game saves in the Hall of Fame and ends
 *  on the title screen is from Diamond and Pearl, which these games follow.
 *
 */

#include <chrono>
#include <cstddef>
#include "Common/Cpp/Time.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "PokemonBDSP/Programs/AutoStory/Detect/PokemonBDSP_AutoStoryTitleDetector.h"
#include "PokemonBDSP_AutoStoryHallOfFame.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace std::chrono_literals;


namespace{

bool title_now(VideoStream& stream, ProControllerContext& context){
    context.wait_for_all_requests();
    const VideoSnapshot frame = stream.video().snapshot();
    return frame && title_screen_shown(*frame.frame);
}

//  The title once more in the next looks, without a press: a picture of the
//  credits can look like it for a moment.
bool title_stays(VideoStream& stream, ProControllerContext& context){
    size_t seen = 0;
    for (size_t look = 0; look < 6; look++){
        context.wait_for(700ms);
        seen += title_now(stream, context) ? 1 : 0;
    }
    return seen >= 2;
}

}


bool watch_hall_of_fame(VideoStream& stream, ProControllerContext& context){
    stream.log("The Hall of Fame and the credits: A now and then, until the title screen.", COLOR_BLUE);
    const WallClock deadline = current_time() + 30min;
    while (current_time() < deadline){
        if (title_now(stream, context) && title_stays(stream, context)){
            stream.log("The title screen: the credits are over.", COLOR_BLUE);
            return true;
        }
        pbf_press_button(context, BUTTON_A, 160ms, 2840ms);
    }
    context.wait_for_all_requests();
    stream.log("No title screen in half an hour.", COLOR_ORANGE);
    return false;
}



}
}
}
