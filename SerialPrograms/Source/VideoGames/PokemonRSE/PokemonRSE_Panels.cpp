/*  Pokemon RSE Panels
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "CommonFramework/StaticGlobals.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "Pokemon/Pokemon_Strings.h"
#include "PokemonRSE_Panels.h"
#include "AIPlaysAll/AIPlaysAll_PokemonWishmakerPrograms.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_Program.h"

#include "PokemonRSE_Settings.h"

#include "Programs/AutoStory/PokemonRSE_AutoStory.h"
#include "Programs/Farming/PokemonRSE_BerryBlender.h"
#include "Programs/RngManipulation/PokemonRSE_CatchRng.h"
#include "Programs/RngManipulation/PokemonRSE_EggPlanner.h"
#include "Programs/RngManipulation/PokemonRSE_EggRng.h"
#include "Programs/RngManipulation/PokemonRSE_SidFinder.h"
#include "Programs/RngManipulation/PokemonRSE_Lottery.h"
#include "Programs/RngManipulation/PokemonRSE_StarterRng.h"
#include "Programs/RngManipulation/PokemonRSE_StaticRng.h"
#include "Programs/RngManipulation/PokemonRSE_TrainerIdFinder.h"
#include "Programs/RngManipulation/PokemonRSE_WildRng.h"
#include "Programs/Farming/PokemonRSE_LevelTrainer.h"
#include "Programs/Farming/PokemonRSE_LightBallFarmer.h"
#include "Programs/ShinyHunting/PokemonRSE_AudioStarterReset.h"
#include "Programs/ShinyHunting/PokemonRSE_EggHunt.h"
#include "Programs/ShinyHunting/PokemonRSE_GiftReset.h"
#include "Programs/ShinyHunting/PokemonRSE_GoalsAndCatches.h"
#include "Programs/ShinyHunting/PokemonRSE_LegendaryReset.h"
#include "Programs/ShinyHunting/PokemonRSE_LegendaryRunAway-Emerald.h"
#include "Programs/ShinyHunting/PokemonRSE_RoamerReset.h"
#include "Programs/ShinyHunting/PokemonRSE_ShinyHunt-Deoxys.h"
#include "Programs/ShinyHunting/PokemonRSE_ShinyHunt-Mew.h"
#include "Programs/ShinyHunting/PokemonRSE_ShinyHunt-RockSmash.h"
#include "Programs/ShinyHunting/PokemonRSE_ShinyHunt-Wild.h"
#include "Programs/ShinyHunting/PokemonRSE_StarterReset.h"

#include "Programs/TestPrograms/PokemonRSE_SoundListener.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{



PanelListFactory::PanelListFactory()
    : PanelListDescriptor(
        Pokemon::STRING_POKEMON + " Ruby, Sapphire, and Emerald",
        RESOURCE_PATH() + "CategoryIcons/PokemonRS.png"
    )
{}

std::vector<PanelEntry> PanelListFactory::make_panels() const{
    std::vector<PanelEntry> ret;
    
    ret.emplace_back("---- Settings ----");
    ret.emplace_back(make_OptionsPanel<GameSettingsPanel>());

    //  AIPlaysAll: Claude plays toward a goal the user writes down.
    ret.emplace_back("---- AI ----");
    ret.emplace_back(AIPlaysAll::ClaudePlays::make_claude_plays(AIPlaysAll::ClaudePlays::GameId::RUBY_SAPPHIRE_EMERALD));

    //  AIPlaysAll: the story of the three games on generated routes (experimental).
    ret.emplace_back("---- Story ----");
    ret.emplace_back(make_SingleSwitchProgram<AutoStory>());

    ret.emplace_back("---- Shiny Hunting (Ruby/Sapphire) ----"); //Remove RS only if E is fixed
    ret.emplace_back(make_SingleSwitchProgram<AudioStarterReset>());
    ret.emplace_back(make_SingleSwitchProgram<LegendaryReset>());
    ret.emplace_back(make_SingleSwitchProgram<GiftReset>());
    //  AIPlaysAll: the Jirachi of the GameCube's bonus disc (experimental).
    AIPlaysAll::add_wishmaker_programs(ret);

    ret.emplace_back("---- Shiny Hunting (Emerald only) ----");
    ret.emplace_back(make_SingleSwitchProgram<LegendaryRunAwayEmerald>());
    ret.emplace_back(make_SingleSwitchProgram<ShinyHuntDeoxys>());
    ret.emplace_back(make_SingleSwitchProgram<ShinyHuntMew>());
    //  AIPlaysAll: eggs of the Day Care or the Wynaut egg, and the rocks that Rock Smash breaks.
    ret.emplace_back(make_SingleSwitchProgram<EggHunt>());
    ret.emplace_back(make_SingleSwitchProgram<ShinyHuntRockSmash>());

    //  AIPlaysAll: wild Pokémon where the player stands (turning in place or fishing).
    ret.emplace_back("---- Shiny Hunting (wild) ----");
    ret.emplace_back(make_SingleSwitchProgram<ShinyHuntWild>());

    //  AIPlaysAll: the Latios or Latias that roams after the Hall of Fame.
    ret.emplace_back(make_SingleSwitchProgram<RoamerReset>());
    //  AIPlaysAll: what was met, and the wish list of the hunts.
    ret.emplace_back(make_OptionsPanel<GoalsAndCatches>());

    //  AIPlaysAll: the random numbers of the game (experimental).
    ret.emplace_back("---- RNG Manipulation ----");
    ret.emplace_back(make_SingleSwitchProgram<TrainerIdFinder>());
    ret.emplace_back(make_SingleSwitchProgram<SidFinder>());
    ret.emplace_back(make_ComputerProgram<SidList>());
    ret.emplace_back(make_SingleSwitchProgram<StarterRng>());
    ret.emplace_back(make_SingleSwitchProgram<StaticRng>());
    ret.emplace_back(make_SingleSwitchProgram<WildRng>());
    ret.emplace_back(make_SingleSwitchProgram<CatchRng>());
    ret.emplace_back(make_SingleSwitchProgram<EggRng>());
    ret.emplace_back(make_ComputerProgram<EggPlanner>());
    ret.emplace_back(make_ComputerProgram<Lottery>());

    //  AIPlaysAll: training in the grass, and a Light Ball from the Pikachu of the Safari Zone.
    ret.emplace_back("---- Farming ----");
    ret.emplace_back(make_SingleSwitchProgram<LevelTrainer>());
    ret.emplace_back(make_SingleSwitchProgram<LightBallFarmer>());
    //  AIPlaysAll: berries in the BERRY BLENDER (experimental).
    ret.emplace_back(make_SingleSwitchProgram<BerryBlender>());
    

    if (STATIC_GLOBALS.DEVELOPER_MODE){
        ret.emplace_back("---- Test ----");
        ret.emplace_back(make_SingleSwitchProgram<StarterReset>()); //outdated early test program

        ret.emplace_back("---- Developer Tools ----");
        ret.emplace_back(make_SingleSwitchProgram<SoundListener>());
    }

    return ret;
}




}
}
}
