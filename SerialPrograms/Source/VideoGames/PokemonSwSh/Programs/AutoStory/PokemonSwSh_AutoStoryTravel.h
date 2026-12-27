/*  PokemonSwSh AutoStory: trains, taxis and people to ask
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Each step that needs to see more than StoryScreen gets it as a function, so
 *  that the tests can say what it sees.
 *
 *  Ported from GamePilot (https://github.com/dayfine/GamePilot, MIT,
 *  Copyright (c) 2026 dayfine), with its timings.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryTravel_H
#define PokemonAutomation_PokemonSwSh_AutoStoryTravel_H

#include <functional>
#include <optional>
#include <string>
#include "PokemonSwSh_AutoStoryBackend.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//
//  Trains
//

//  The highlighted row, from 0, of the list of places that the attendant of a
//  station asks about. None: no such list.
std::optional<size_t> read_station_menu(const ImageViewRGB32& frame);

//  From in front of the attendant of Wedgehurst Station, up to the train.
//  Needs the game's expansion The Crown Tundra: without it the list does not
//  come.
StoryResult board_crown_tundra_train(
    SwShStoryBackend& backend, const std::function<std::optional<size_t>()>& station_row
);
//  From in front of the attendant of the Crown Tundra's station.
StoryResult board_wild_area_train(
    SwShStoryBackend& backend, const std::function<std::optional<size_t>()>& station_row
);


//
//  The Max Lair
//

//  "Yes" highlighted on a question of a dialog.
bool story_yes_highlighted(const ImageViewRGB32& frame);

//  Talks to the scientist of the Max Lair and lets her explain the Dynamax
//  Adventures, until the player can walk again.
StoryResult hear_max_lair_explanation(
    SwShStoryBackend& backend, const std::function<bool()>& yes_highlighted
);

//  Where the clock on the Crown Tundra's station is: the left edge of its face,
//  in pixels of a 1920 wide frame. None: it is not in view.
std::optional<double> find_station_clock(const ImageViewRGB32& frame);

//  Turns a free camera until the door under the clock is straight ahead.
StoryResult aim_camera_at_station(
    SwShStoryBackend& backend, const std::function<std::optional<double>()>& clock_x
);


//
//  The Gym Challenge
//

//  Whether the keypad for the number on the uniform shows, with a number that
//  can be confirmed.
bool uniform_number_can_be_confirmed(const ImageViewRGB32& frame);

//  Signs up, with the number that the game proposes.
StoryResult enter_uniform_number(
    SwShStoryBackend& backend, const std::function<bool()>& can_be_confirmed
);


//
//  The Flying Taxi
//

enum class StoryTaxiStop{
    TURFFIELD,
    MOTOSTOKE,
    MOTOSTOKE_WEST_CENTER,
    HULBURY,
    MOTOSTOKE_OUTSKIRTS,
};
//  "motostoke_west_pokemon_center" and so on, as the checkpoints call them.
std::optional<StoryTaxiStop> story_taxi_stop(const std::string& name);

//  "from": where the cursor of the Town Map is when it opens.
StoryResult fly_story_taxi(SwShStoryBackend& backend, StoryTaxiStop from, StoryTaxiStop to);



}
}
}
#endif
