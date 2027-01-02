/*  PokemonSwSh AutoStory: ways with scenes that nobody counted
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Between two places of the story there can be one scene or three, a walk
 *  between them or none, a desk that asks something, and a night in a hotel that
 *  not every guide has. These steps go on until they are where the plan wants
 *  them to be.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryJourney_H
#define PokemonAutomation_PokemonSwSh_AutoStoryJourney_H

#include <functional>
#include <string>
#include <vector>
#include "Common/Cpp/Json/JsonObject.h"
#include "PokemonSwSh_AutoStoryBackend.h"
#include "PokemonSwSh_AutoStoryExplore.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  How a journey finds its way.
struct StoryGuide{
    //  One search, as explore_story() does it.
    std::function<StoryResult(const StoryExplore& explore)> explore;
    //  The name of the place that the player is in. "": it cannot be read.
    std::function<std::string()> place;
};
StoryGuide story_guide(SwShStoryBackend& backend);


//  Straight on, through doors, texts and scenes. What stands in the way is
//  talked to with A, and then walked around.
struct StoryGoOn{
    enum class Until{
        //  The menu of a battle shows. It is not fought.
        BATTLE,
        //  A text or a scene is over.
        SCENE,
        //  The player can walk in one of "places". Battles are fought.
        PLACE,
    };
    //  Clockwise from up on the screen.
    double degrees = 0;
    Until until = Until::BATTLE;
    //  The names that the save screen gives them. Where the place cannot be
    //  read, another goal in the X menu after a scene is taken for it. Where that
    //  is not seen either, it goes on.
    std::vector<std::string> places = {};
    //  Of walking, without the scenes.
    Milliseconds limit = std::chrono::minutes(10);
    //  When it does not get there, the checkpoint goes on at its next step with
    //  this action. "": it fails. (A lost battle always does.)
    std::string or_skip_to = {};
};
//  The args of a step "go_on". Throws ParseException if they are wrong.
StoryGoOn read_story_go_on(const JsonObject& args);
StoryResult go_on_story(SwShStoryBackend& backend, const StoryGoOn& way, const StoryGuide& guide);


//  A search that has to end in one of "places".
struct StoryPlaceSearch{
    StoryExplore explore;
    //  None: the end of the search is enough, wherever it is.
    std::vector<std::string> places = {};
    //  A house has its door in the south. When the search went into a wrong one,
    //  this is the way from its door to the right one. Empty: it does not leave,
    //  and searches on from there with the same hints.
    std::vector<StoryHint> from_wrong_door = {};
    //  At most, for ways with more than one scene or door. Wrong doors of an earlier
    //  try do not count, nor do a few scenes that were taken for a door.
    size_t searches = 4;
    //  As in StoryGoOn.
    std::string or_skip_to = {};
};
//  The args of a step "explore_to_place". Throws ParseException if they are wrong.
StoryPlaceSearch read_story_place_search(const JsonObject& args);
//  Searches and plays through what that finds, more than once if needed. Nothing
//  is done if the player is there already. Where the place cannot be read, the
//  first door is taken for the right one, or after a scene another goal in the X
//  menu.
StoryResult search_story_place(SwShStoryBackend& backend, const StoryPlaceSearch& search, const StoryGuide& guide);


//  A failure that the checkpoint has another way around: it goes on at its next step
//  with the action "to". "": it has none. A lost battle stays a failure.
StoryResult or_skip_story(StoryResult failure, const std::string& to);

//  The checkpoint goes on at its next step "to" when the player is surely in
//  "place", or ("there" is false) when the player is not surely in it.
StoryResult skip_by_story_place(const std::string& place, bool there, const std::string& to, const StoryGuide& guide);



}
}
}
#endif
