/*  PokemonSwSh AutoStory: onto the Rotom Bike
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryBike_H
#define PokemonAutomation_PokemonSwSh_AutoStoryBike_H

#include "PokemonSwSh_AutoStoryBackend.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  Onto the bike, for when nobody knows whether the player sits on it already:
//  + gets on and off, and nothing on the screen says which. So the player goes
//  a little that way ("degrees" clockwise from up on the screen), presses + and
//  goes back, and the program compares how fast the ground went. Wild battles and
//  texts on the way are cleared. When the ground says nothing (snow without a
//  pattern), it is a guess and no failure: one press of + the first time, none the
//  next time, so that a second try from the same save is another one.
StoryResult get_on_story_bike(SwShStoryBackend& backend, double degrees);



}
}
}
#endif
