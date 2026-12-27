/*  RSE Egg Planner
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Looks for the best egg that a pair in the Day Care can give, and says at which
 *  two moments to take it. Only calculates: PokemonRSE_EggCore.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_EggPlanner_H
#define PokemonAutomation_PokemonRSE_EggPlanner_H

#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/TextEditOption.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "Pokemon/Options/Pokemon_NameSelectOption.h"
#include "VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_EggRng.h"
#include "PokemonRSE_EggCore.h"
#include "PokemonRSE_RngOptions.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


//  Emerald: the random numbers on top of one per picture when nothing was opened. Players measured these on a GBA.
enum class StoryState{
    BEFORE_CREDITS,
    LATI_ROAMS,
    LATI_CAUGHT,
};
int base_calibration(StoryState state);

const EnumDropdownDatabase<StoryState>& story_states();
const EnumDropdownDatabase<Pokemon::AdvEggCompatibility>& egg_compatibilities();
//  In the order of the game's own table. Many Pokemon have only one: then it does not matter.
const EnumDropdownDatabase<Pokemon::AdvAbility>& egg_abilities();

EggParents read_parents(const PokemonFRLG::ParentIVsTable& table, Pokemon::AdvEggCompatibility compatibility);


class EggPlanner_Descriptor : public ComputerProgramDescriptor{
public:
    EggPlanner_Descriptor();
};

class EggPlanner : public ComputerProgramInstance, private ConfigOption::Listener{
public:
    using Descriptor = EggPlanner_Descriptor;
    ~EggPlanner();
    EggPlanner();

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override;

private:
    virtual void on_config_value_changed(void* object) override;

    enum class Game{
        EMERALD,
        DRY_BATTERY,
    };

    StaticTextOption HOW_TO;
    EnumDropdownOption<Game> GAME;
    Pokemon::PokemonNameSelectOption EGG_SPECIES;
    EnumDropdownOption<Pokemon::AdvEggCompatibility> COMPATIBILITY;
    PokemonFRLG::ParentIVsTable PARENTS;
    RngFilterOption WANTED;
    EnumDropdownOption<Pokemon::AdvAbility> ABILITY;
    EnumDropdownOption<StoryState> STORY;
    SimpleIntegerOption<uint32_t> FIRST_SECONDS;
    SimpleIntegerOption<uint16_t> MOST_BAGS;
    TextEditOption PLAN;
};


}
}
}
#endif
