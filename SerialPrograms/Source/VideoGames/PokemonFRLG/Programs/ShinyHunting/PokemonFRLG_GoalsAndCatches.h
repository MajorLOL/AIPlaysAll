/*  Goals and Catches
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The page of AIPlaysAll_HuntOverview.h for FireRed and LeafGreen.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_GoalsAndCatches_H
#define PokemonAutomation_PokemonFRLG_GoalsAndCatches_H

#include "AIPlaysAll/AIPlaysAll_HuntOverview.h"

namespace PokemonAutomation{
class JsonValue;
namespace NintendoSwitch{
namespace PokemonFRLG{


//  The catches in the saved options of the Auto Story.
std::map<std::string, AIPlaysAll::CaughtSpecies> story_catches(const JsonValue& options);


class GoalsAndCatches_Descriptor : public OptionsPanelDescriptor{
public:
    GoalsAndCatches_Descriptor();
};

class GoalsAndCatches : public AIPlaysAll::HuntOverviewPanel{
public:
    using Descriptor = GoalsAndCatches_Descriptor;
    GoalsAndCatches();
};


void add_tests_GoalsAndCatches(UnitTestDatabase& database);


}
}
}
#endif
