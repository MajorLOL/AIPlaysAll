/*  BDSP AutoStory - Events
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <utility>
#include "PokemonBDSP_AutoStoryEvents.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


const StoryEvents& story_events(){
    static const StoryEvents events = []{
        StoryEvents ret;
        add_lake_events(ret);
        add_sandgem_events(ret);
        add_jubilife_events(ret);
        add_oreburgh_events(ret);
        add_route204_events(ret);
        add_journey_events(ret);
        return ret;
    }();
    return events;
}

StoryEvent console_event(std::function<void(VideoStream& stream, ProControllerContext& context)> action){
    return [action = std::move(action)](StoryEnv& console, BdspRunState&, const BdspStep&) -> std::optional<Pokemon::StoryFailure>{
        action(console.env.console, console.context);
        return std::nullopt;
    };
}



} // namespace PokemonBDSP
} // namespace NintendoSwitch
} // namespace PokemonAutomation
