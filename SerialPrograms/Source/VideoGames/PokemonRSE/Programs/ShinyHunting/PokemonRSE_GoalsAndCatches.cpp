/*  Goals and Catches
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "Pokemon/Pokemon_Strings.h"
#include "PokemonRSE_GoalsAndCatches.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


GoalsAndCatches_Descriptor::GoalsAndCatches_Descriptor()
    : OptionsPanelDescriptor(
        "PokemonRSE:GoalsAndCatches",
        Pokemon::STRING_POKEMON + " RSE", "Goals and Catches",
        "",
        "What the programs met, and the shinies you still want.",
        PanelQualityStanding::EXPERIMENTAL,
        false
    )
{}

GoalsAndCatches::GoalsAndCatches()
    : HuntOverviewPanel("PokemonRSE")
{}



}
}
}
