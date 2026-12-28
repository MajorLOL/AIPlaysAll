/*  Goals and Catches
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The page of AIPlaysAll_HuntOverview.h for Ruby, Sapphire and Emerald. There is
 *  no list of catches: the Emerald story does not catch.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_GoalsAndCatches_H
#define PokemonAutomation_PokemonRSE_GoalsAndCatches_H

#include "AIPlaysAll/AIPlaysAll_HuntOverview.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


class GoalsAndCatches_Descriptor : public OptionsPanelDescriptor{
public:
    GoalsAndCatches_Descriptor();
};

class GoalsAndCatches : public AIPlaysAll::HuntOverviewPanel{
public:
    using Descriptor = GoalsAndCatches_Descriptor;
    GoalsAndCatches();
};


}
}
}
#endif
