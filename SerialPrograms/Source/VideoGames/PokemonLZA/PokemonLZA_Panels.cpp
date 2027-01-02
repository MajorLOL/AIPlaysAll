/*  Pokemon LZA Panels
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "CommonFramework/StaticGlobals.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "Pokemon/Pokemon_Strings.h"
#include "PokemonLZA_Panels.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_Program.h"
#include "AIPlaysAll/AIPlaysAll_SwitchBoxes.h"

#include "PokemonLZA_Settings.h"

//  General
#include "Programs/PokemonLZA_ClothingBuyer.h"
#include "Programs/PokemonLZA_StallBuyer.h"
#include "Programs/Trading/PokemonLZA_BoxTradeWithCode.h"
#include "Programs/Trading/PokemonLZA_SelfBoxTrade.h"
#include "Programs/Trading/PokemonLZA_TradeHelper.h"
#include "Programs/PokemonLZA_PostKillCatcher.h"
#include "Programs/PokemonLZA_BoxSorter.h"
#include "Programs/NonShinyHunting/PokemonLZA_WeatherFinder.h"
#include "Programs/Farming/PokemonLZA_HyperspaceRewardReset.h"
#include "Programs/Farming/PokemonLZA_DonutMaker.h"
#include "Programs/NonShinyHunting/PokemonLZA_NewSpeciesFinder.h"

//  Trading

//  Farming
#include "Programs/PokemonLZA_TurboMacro.h"
#include "Programs/Farming/PokemonLZA_RestaurantFarmer.h"
#include "Programs/Farming/PokemonLZA_MegaShardFarmer.h"
#include "Programs/Farming/PokemonLZA_JacintheInfiniteFarmer.h"
#include "Programs/Farming/PokemonLZA_FriendshipFarmer.h"
#include "Programs/Farming/PokemonLZA_InPlaceCatcher.h"
#include "Programs/Farming/PokemonLZA_WigglytuffFarmer.h"
#include "Programs/Farming/PokemonLZA_RoyaleFarmer.h"

//  Shiny Hunting
#include "Programs/ShinyHunting/PokemonLZA_AutoFossil.h"
#include "Programs/ShinyHunting/PokemonLZA_ShinyHunt_BenchSit.h"
#include "Programs/ShinyHunting/PokemonLZA_ShinyHunt_OverworldReset.h"
#include "Programs/ShinyHunting/PokemonLZA_BeldumHunter.h"
#include "Programs/ShinyHunting/PokemonLZA_WildZoneEntrance.h"
#include "Programs/ShinyHunting/PokemonLZA_WildZoneCafe.h"
#include "Programs/ShinyHunting/PokemonLZA_ShinyHunt_FlySpotReset.h"
#include "Programs/ShinyHunting/PokemonLZA_ShinyHunt_HyperspaceHunter.h"
#include "Programs/ShinyHunting/PokemonLZA_ShinyHunt_OwnRoute.h"
#include "Programs/ShinyHunting/PokemonLZA_ShinyHunt_HyperspaceLegendary.h"
#include "Programs/ShinyHunting/PokemonLZA_ShuttleRun.h"
#include "Programs/ShinyHunting/PokemonLZA_SewerHunter.h"
#include "Programs/ShinyHunting/PokemonLZA_ShinyHunt_HelioptileHunter.h"

//  Non-Shiny Hunting
#include "Programs/NonShinyHunting/PokemonLZA_StatsReset.h"

//  Developer
#include "Programs/TestPrograms/PokemonLZA_OverworldWatcher.h"
#include "Programs/TestPrograms/PokemonLZA_MoveBoxArrow.h"
#include "Programs/TestPrograms/PokemonLZA_TestBoxCellInfo.h"
#include "InferenceTraining/PokemonLZA_GenerateLocationNameOCR.h"
#include "Programs/AutoStory/PokemonLZA_AutoStory.h"
#include "Programs/Pilot/PokemonLZA_FollowStory.h"
#include "Programs/Pilot/PokemonLZA_MegaDimension.h"
#include "Programs/MysteryGift/PokemonLZA_ClaimMysteryGift.h"
#include "Programs/MysteryGift/PokemonLZA_ClaimVivillonProfiles.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{



PanelListFactory::PanelListFactory()
    : PanelListDescriptor(
        Pokemon::STRING_POKEMON + " Legends: Z-A",
        RESOURCE_PATH() + "CategoryIcons/PokemonLZA.png"
    )
{}

std::vector<PanelEntry> PanelListFactory::make_panels() const{
    std::vector<PanelEntry> ret;

    ret.emplace_back("---- Settings ----");
    ret.emplace_back(make_OptionsPanel<GameSettingsPanel>());

    //  AIPlaysAll: Claude plays toward a goal the user writes down.
    ret.emplace_back("---- AI ----");
    ret.emplace_back(AIPlaysAll::ClaudePlays::make_claude_plays(AIPlaysAll::ClaudePlays::GameId::LEGENDS_ZA));

    //  AIPlaysAll: the story, from dayfine's fork.
    ret.emplace_back("---- Story ----");
    ret.emplace_back(make_SingleSwitchProgram<AutoStory>());
    ret.emplace_back(make_SingleSwitchProgram<FollowStory>());
    ret.emplace_back(make_SingleSwitchProgram<MegaDimension>());
    ret.emplace_back(make_SingleSwitchProgram<ClaimMysteryGift>());
    ret.emplace_back(make_SingleSwitchProgram<ClaimVivillonProfiles>());

    ret.emplace_back("---- General ----");
    ret.emplace_back(make_SingleSwitchProgram<ClothingBuyer>());
    ret.emplace_back(make_SingleSwitchProgram<StallBuyer>());
    ret.emplace_back(make_MultiSwitchProgram<TradeHelper>());
    ret.emplace_back(make_MultiSwitchProgram<SelfBoxTrade>());
    ret.emplace_back(make_SingleSwitchProgram<BoxTradeWithCode>());
    ret.emplace_back(make_SingleSwitchProgram<PostKillCatcher>());
    ret.emplace_back(make_SingleSwitchProgram<BoxSorter>());
    ret.emplace_back(make_SingleSwitchProgram<WeatherFinder>());
    ret.emplace_back(make_SingleSwitchProgram<NewSpeciesFinder>());
    ret.emplace_back(make_SingleSwitchProgram<HyperspaceRewardReset>());
    ret.emplace_back(make_SingleSwitchProgram<DonutMaker>());
    if (IS_BETA_VERSION){
    }

    ret.emplace_back("---- Farming ----");
    ret.emplace_back(make_SingleSwitchProgram<RestaurantFarmer>());
    ret.emplace_back(make_SingleSwitchProgram<MegaShardFarmer>());
    ret.emplace_back(make_SingleSwitchProgram<JacintheInfiniteFarmer>());
    ret.emplace_back(make_SingleSwitchProgram<FriendshipFarmer>());
    ret.emplace_back(make_SingleSwitchProgram<InPlaceCatcher>());
    ret.emplace_back(make_SingleSwitchProgram<WigglytuffFarmer>());
    ret.emplace_back(make_SingleSwitchProgram<RoyaleFarmer>());
    if (IS_BETA_VERSION){
    }

    ret.emplace_back("---- Shiny Hunting ----");
    ret.emplace_back(make_SingleSwitchProgram<AutoFossil>());
    ret.emplace_back(make_SingleSwitchProgram<ShinyHunt_BenchSit>());
    ret.emplace_back(make_SingleSwitchProgram<ShinyHunt_OverworldReset>());
    ret.emplace_back(make_SingleSwitchProgram<ShinyHunt_WildZoneEntrance>());
    ret.emplace_back(make_SingleSwitchProgram<ShinyHunt_WildZoneCafe>());
    ret.emplace_back(make_SingleSwitchProgram<ShinyHunt_FlySpotReset>());
    ret.emplace_back(make_SingleSwitchProgram<ShinyHunt_SewerHunter>());
    ret.emplace_back(make_SingleSwitchProgram<ShinyHunt_HelioptileHunter>());
    ret.emplace_back(make_SingleSwitchProgram<ShinyHunt_HyperspaceLegendary>());
    ret.emplace_back(make_SingleSwitchProgram<LZA_TurboMacro>());
    ret.emplace_back(make_SingleSwitchProgram<ShinyHunt_ShuttleRun>());
    //  AIPlaysAll: a route of the player's own. The two below it were in
    //  developer mode only.
    ret.emplace_back(make_SingleSwitchProgram<ShinyHunt_OwnRoute>());
    ret.emplace_back(make_SingleSwitchProgram<ShinyHunt_HyperspaceHunter>());
    ret.emplace_back(make_SingleSwitchProgram<BeldumHunter>());

//    ret.emplace_back("---- Non-Shiny Hunting ----");
    if (IS_BETA_VERSION){
    }

    //  AIPlaysAll: only with a modded Switch (sys-botbase); not needed otherwise.
    ret.emplace_back("---- Modded Switch only ----");
    ret.emplace_back(AIPlaysAll::SwitchBoxes::make_BoxReader(AIPlaysAll::SwitchBoxes::Game::LEGENDS_ZA));

    ret.emplace_back("---- Public Betas ----");
    ret.emplace_back(make_SingleSwitchProgram<StatsReset>());

    if (STATIC_GLOBALS.DEVELOPER_MODE){
        ret.emplace_back("---- Developer Tools ----");
        ret.emplace_back(make_SingleSwitchProgram<OverworldWatcher>());
        ret.emplace_back(make_SingleSwitchProgram<MoveBoxArrow>());
        ret.emplace_back(make_SingleSwitchProgram<TestBoxCellInfo>());
        ret.emplace_back(make_SingleSwitchProgram<GenerateLocationNameOCR>());
    }
    return ret;
}



}
}
}
