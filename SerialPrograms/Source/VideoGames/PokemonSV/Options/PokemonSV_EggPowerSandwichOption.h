/*  Egg Power Sandwich Option
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonSV_EggPowerSandwichOption_H
#define PokemonAutomation_PokemonSV_EggPowerSandwichOption_H

#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "VideoGames/PokemonSV/Programs/Sandwiches/PokemonSV_SandwichRoutines.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{



class EggPowerSandwichOption : public GroupOption{
public:
    EggPowerSandwichOption();

    // Make sure herb indices are correct. If they are wrong, throw UserSetUpError.
    // void make_egg_sandwich()

public:
    SimpleIntegerOption<uint64_t> MAX_NUM_SANDWICHES;
    EnumDropdownOption<EggSandwichType> EGG_SANDWICH_TYPE;

    //  AIPlaysAll: 0 = automatic. Use "basket_wait_seconds()".
    SimpleIntegerOption<uint16_t> BASKET_WAIT;

    size_t basket_wait_seconds() const;
};


//  AIPlaysAll: how many seconds to wait between two visits to the egg basket.
//  "option" is what the user entered: 0 is automatic, which depends on the sandwich.
size_t egg_basket_wait_seconds(uint16_t option, EggSandwichType sandwich);




}
}
}
#endif
