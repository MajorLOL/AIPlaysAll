/*  Egg Power Sandwich Option
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include "PokemonSV_EggPowerSandwichOption.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{



EggPowerSandwichOption::EggPowerSandwichOption()
    : GroupOption("Egg Power Sandwich", LockMode::UNLOCK_WHILE_RUNNING)
    , MAX_NUM_SANDWICHES(
        "<b>Max Sandwiches:</b><br>How many sandwiches you can make before running out of ingredients.",
        LockMode::UNLOCK_WHILE_RUNNING,
        100, 0, 999
    )
    , EGG_SANDWICH_TYPE(
        "<b>Sandwich Recipe:</b><br>Which sandwich to get egg power.<br>"
        "<b>Great Peanut Butter Sandwich</b>: Use recipe No. 17. Must have enough ingredients to make it and ALL the other unlocked sandwich recipes for reliable recipe detection.<br>"
        "<b>Two Sweet/Sweet and Salty/Sweet and Bitter Herbs and Lettuce</b>: use the Lettuce and two Herbs. Must provide Game Language option to read ingredient lists.",
        {
            {EggSandwichType::GREAT_PEANUT_BUTTER, "great-peanut-butter", "Great Peanut Butter Sandwich"},
            {EggSandwichType::TWO_SWEET_HERBS, "two-sweet-herbs", "Two Sweet Herbs and Lettuce"},
            {EggSandwichType::SALTY_SWEET_HERBS, "salty-sweet-herbs", "Sweet and Salty Herbs and Lettuce"},
            {EggSandwichType::BITTER_SWEET_HERBS, "bitter-sweet-herbs", "Sweet and Bitter Herbs and Lettuce"},
        },
        LockMode::UNLOCK_WHILE_RUNNING,
        EggSandwichType::GREAT_PEANUT_BUTTER
    )
    , BASKET_WAIT(
        "<b>Seconds between Basket Checks:</b><br>"
        "How long to wait before looking in the egg basket again: 30 to 600 seconds. A shorter wait gives fewer eggs per visit.<br>"
        "0 = automatic: 180 seconds with the Great Peanut Butter Sandwich, 120 seconds with the others.",
        LockMode::UNLOCK_WHILE_RUNNING,
        0, 0, 600
    )
{
    PA_ADD_OPTION(MAX_NUM_SANDWICHES);
    PA_ADD_OPTION(EGG_SANDWICH_TYPE);
    PA_ADD_OPTION(BASKET_WAIT);
}

size_t EggPowerSandwichOption::basket_wait_seconds() const{
    return egg_basket_wait_seconds(BASKET_WAIT, EGG_SANDWICH_TYPE);
}

size_t egg_basket_wait_seconds(uint16_t option, EggSandwichType sandwich){
    if (option == 0){
        return sandwich == EggSandwichType::GREAT_PEANUT_BUTTER ? 180 : 120;
    }
    //  "collect_eggs_after_sandwich()" never waits less than 30 seconds either.
    return std::max<size_t>(option, 30);
}





}
}
}
