/*  BDSP Static Spot Option
 *
 *  From: AIPlaysAll
 *
 *  Where a Pokemon from PokemonBDSP_StaticSpots is met, as the user sets it.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_StaticSpotOption_H
#define PokemonAutomation_PokemonBDSP_StaticSpotOption_H

#include <stdint.h>
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "PokemonBDSP/Options/PokemonBDSP_RngOptions.h"
#include "PokemonBDSP/Rng/PokemonBDSP_BoxDrawing.h"
#include "PokemonBDSP_StaticSpots.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


class StaticSpotOption : public GroupOption{
public:
    StaticSpotOption();

    //  Show what can be set for "spot", or hide everything if it is nullptr.
    void show_for(const StaticSpot* spot);
    //  Fill in the walk that "spot" starts with.
    void set_walk(const StaticSpotWalk& start);

    //  The walk to "spot". A slate's room is always the same, so it does not come from the options.
    StaticSpotWalk walk(const StaticSpot& spot) const;

public:
    EnumDropdownOption<StaticEntrance> ENTRANCE;
    SimpleIntegerOption<uint16_t> WALK_MILLISECONDS;
    EnumDropdownOption<DpadPosition> TOWARD_POKEMON;
    SimpleIntegerOption<uint8_t> PRESSES;
    SimpleIntegerOption<uint8_t> HUMANOIDS;

    //  The player's eye next to the Pokemon.
    RngDrawEyeBoxOption DRAW_EYE_BOX;
    BoxConfirmButton USE_EYE_BOX;
    RngEyeBoxOption EYE_BOX;
};


}
}
}
#endif
