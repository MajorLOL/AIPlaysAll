/*  PokemonLZA - Name plate of the locked target
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Whether the wild Pokemon that is locked on to was caught before, with a look
 *  at whether there is a name plate at all: a green bar alone is also in grass,
 *  on the map and in menus.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_LockTargetPlate_H
#define PokemonAutomation_PokemonLZA_LockTargetPlate_H

#include "CommonFramework/ImageTypes/ImageViewRGB32.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


enum class PlateReading{
    NO_PLATE,
    CAUGHT,
    NOT_CAUGHT,
    //  Something red is where the Poke Ball would be, but too little of it.
    UNSURE,
};

struct LockTargetPlate{
    PlateReading reading = PlateReading::NO_PLATE;
    //  The middle of its HP bar, in parts of the screen.
    double x = 0;
    double y = 0;
};

//  Reads the plate of a Pokemon with a green HP bar; others show no plate here.
LockTargetPlate read_lock_target_plate(const ImageViewRGB32& screen);



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
