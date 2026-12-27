/*  Max Lair Options (Dynite Ore)
 *
 *  AIPlaysAll: how much ore to keep, and when to earn it back.
 *
 */

#include "Pokemon/Pokemon_Strings.h"
#include "PokemonSwSh_MaxLair_Options_Ore.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{
namespace MaxLairInternal{
using namespace Pokemon;



OreOptions::OreOptions(bool can_earn)
    : GroupOption("Dynite Ore", LockMode::LOCK_WHILE_RUNNING)
    , m_can_earn(can_earn)
    , KEEP(
        "<b>Ore to Keep:</b><br>"
        "Stop the program before your Dynite Ore can get below this number. "
        "The game asks up to 10 ore when you keep leaving adventures early, "
        "so the program stops when you have less than this number plus 10.",
        LockMode::LOCK_WHILE_RUNNING,
        10, 0, 989
    )
    , EARN_BELOW(
        "<b>Earn Ore Below:</b><br>"
        "With less ore than this, the program finishes its adventures instead of resetting the game, until it has enough ore again. "
        "This must be at least 20 more than \"Ore to Keep\". Set to zero to never do this.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 999
    )
    , EARN_UNTIL(
        "<b>Earn Ore Until:</b><br>"
        "Reset the game again from this much ore.",
        LockMode::LOCK_WHILE_RUNNING,
        100, 1, 999
    )
    , EARN_DESCRIPTION(
        "A finished adventure gives 1 ore for each " + STRING_POKEMON + " that you beat and 2 more for beating the boss. "
        "You get more if nobody faints or if you play with others. "
        "It also makes the next two resets free.<br>"
        "Finishing adventures uses up balls. The boss is never taken. "
        "While the host earns ore, it plays against any boss, so that the path of your Boss Slot stays saved."
    )
{
    PA_ADD_OPTION(KEEP);
    if (can_earn){
        PA_ADD_OPTION(EARN_BELOW);
        PA_ADD_OPTION(EARN_UNTIL);
        PA_ADD_STATIC(EARN_DESCRIPTION);
    }
}

OreLimits OreOptions::limits() const{
    OreLimits limits;
    limits.keep = KEEP;
    limits.earn_below = m_can_earn ? (uint16_t)EARN_BELOW : (uint16_t)0;
    limits.earn_until = EARN_UNTIL;
    return limits;
}

std::string OreOptions::check_validity(size_t boss_slot, bool host_resets) const{
    OreLimits limits = this->limits();
    std::string error = limits.check_validity();
    if (!error.empty()){
        return error;
    }
    if (limits.earn_below != 0 && boss_slot == 0 && host_resets){
        return "\"Earn Ore Below\" needs a Boss Slot. "
            "The host now resets to keep a path that is not saved, and it would lose that path by finishing an adventure. "
            "Save the path in the game first and choose its slot.";
    }
    return std::string();
}




}
}
}
}
