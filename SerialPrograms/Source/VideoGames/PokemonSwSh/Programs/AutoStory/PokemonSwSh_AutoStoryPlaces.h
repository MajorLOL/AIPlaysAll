/*  PokemonSwSh AutoStory: where the player is, Pokemon Centers, and a taxi to
 *  a place by its name
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryPlaces_H
#define PokemonAutomation_PokemonSwSh_AutoStoryPlaces_H

#include <string>
#include "PokemonSwSh_AutoStoryBackend.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  Where the player is, as the game's save screen says it, and back out of it
//  without a save. "": it cannot be read (only English can).
std::string look_at_story_place(SwShStoryBackend& backend);

//  A failure when the save screen names another place than "place". What cannot
//  be read passes.
StoryResult expect_story_place(SwShStoryBackend& backend, const std::string& place);

//  From just inside the door of a Pokemon Center: to the counter and the nurse,
//  until the player can walk again. When her question was not seen, and the first
//  Pokemon surely is not healed, she is asked once more.
StoryResult heal_at_story_center(SwShStoryBackend& backend);

//  Where the Flying Taxi goes to: "goal", to the flag of the story on the Town
//  Map, or the English name of a town that the player has been to, as the save
//  screen says it. "stop" is which of its taxi places: 1 is the town's own point
//  on the map.
//      Motostoke:      2 is the one in the west
//      Hammerlocke:    2 is the one in the west (the vault, Route 6),
//                      3 is the one in the east (the station)
//      Wyndon:         2 is the one at the stadium, in the north-east
//  "Route 10" is the camp there.
bool story_taxi_goes_to(const std::string& place, size_t stop);
StoryResult fly_story_taxi_to(SwShStoryBackend& backend, const std::string& place, size_t stop);

//  Through the credits to the title screen, and into the save that the game made
//  itself.
StoryResult watch_story_credits(SwShStoryBackend& backend);



}
}
}
#endif
