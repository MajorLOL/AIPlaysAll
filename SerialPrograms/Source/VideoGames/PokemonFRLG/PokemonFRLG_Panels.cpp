/*  Pokemon FRLG Panels
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "CommonFramework/StaticGlobals.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "Pokemon/Pokemon_Strings.h"
#include "PokemonFRLG_Panels.h"

#include "PokemonFRLG_Settings.h"
#include "Programs/AutoStory/PokemonFRLG_AutoStory.h"
#include "Programs/BoxOrganization/PokemonFRLG_BoxNamer.h"
#include "Programs/ClaudePlays/PokemonFRLG_AiComparison.h"
#include "Programs/ClaudePlays/PokemonFRLG_ClaudePlays.h"
#include "Programs/BoxOrganization/PokemonFRLG_BoxSorter.h"
#include "Programs/BoxOrganization/PokemonFRLG_BoxSorterLivingDex.h"
#include "Programs/Farming/PokemonFRLG_EggBreeder.h"
#include "Programs/Farming/PokemonFRLG_EliteFourFarmer.h"
#include "Programs/Farming/PokemonFRLG_HeldItemFarmer-SafariZone.h"
#include "Programs/Farming/PokemonFRLG_ItemDuplication.h"
#include "Programs/Farming/PokemonFRLG_NuggetBridgeFarmer.h"
#include "Programs/Farming/PokemonFRLG_PickupFarmer.h"
#include "Programs/Farming/PokemonFRLG_SlotMachineFarmer.h"
#include "Programs/Farming/PokemonFRLG_EvTrainer.h"
#include "Programs/Farming/PokemonFRLG_LevelTrainer.h"
#include "Programs/Farming/PokemonFRLG_VsSeekerTrainer.h"
#include "Programs/Farming/PokemonFRLG_OakChallenge.h"
#include "Programs/ShinyHunting/PokemonFRLG_GiftReset.h"
#include "Programs/ShinyHunting/PokemonFRLG_GoalsAndCatches.h"
#include "Programs/ShinyHunting/PokemonFRLG_LegendaryReset.h"
#include "Programs/ShinyHunting/PokemonFRLG_LegendaryRunAway.h"
#include "Programs/ShinyHunting/PokemonFRLG_PrizeCornerReset.h"
#include "Programs/ShinyHunting/PokemonFRLG_ShinyHunt-Fishing.h"
#include "Programs/ShinyHunting/PokemonFRLG_ShinyHunt-Overworld.h"
#include "Programs/ShinyHunting/PokemonFRLG_ShinyHunt-Repel.h"
#include "Programs/ShinyHunting/PokemonFRLG_ShinyHunt-RockSmash.h"
#include "Programs/ShinyHunting/PokemonFRLG_ShinyHunt-SafariZone.h"
#include "Programs/ShinyHunting/PokemonFRLG_ShinyHunt-SweetScent.h"

#include "Programs/RngManipulation/PokemonFRLG_RngHelper.h"
#include "Programs/RngManipulation/PokemonFRLG_SidFinder.h"
#include "Programs/RngManipulation/PokemonFRLG_SidHelper.h"
#include "Programs/RngManipulation/PokemonFRLG_StarterRng.h"
#include "Programs/RngManipulation/PokemonFRLG_GiftRng.h"
#include "Programs/RngManipulation/PokemonFRLG_StaticRng.h"
#include "Programs/RngManipulation/PokemonFRLG_TrainerIdFinder.h"
#include "Programs/RngManipulation/PokemonFRLG_WildRng.h"
#include "Programs/RngManipulation/PokemonFRLG_RoamingLegendaryRng.h"
#include "Programs/RngManipulation/PokemonFRLG_EggRng.h"

#include "Programs/TestPrograms/PokemonFRLG_InputTimingTest.h"
#include "Programs/TestPrograms/PokemonFRLG_SoundListener.h"
#include "Programs/TestPrograms/PokemonFRLG_ReadStats.h"
#include "Programs/TestPrograms/PokemonFRLG_ReadBattleLevelUp.h"
#include "Programs/TestPrograms/PokemonFRLG_ReadTrainerId.h"
#include "Programs/TestPrograms/PokemonFRLG_ReadEncounter.h"
#include "Programs/TestPrograms/PokemonFRLG_ReadBoxInfo.h"
#include "Programs/TestPrograms/PokemonFRLG_SafariOptimalActionTest.h"
#include "Programs/TestPrograms/PokemonFRLG_TestPartyInference.h"
#include "Programs/Trading/PokemonFRLG_TradeBetweenSwitches.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{



PanelListFactory::PanelListFactory()
    : PanelListDescriptor(
        Pokemon::STRING_POKEMON + " FireRed and LeafGreen",
        RESOURCE_PATH() + "CategoryIcons/PokemonFRLG.png"
    )
{}

std::vector<PanelEntry> PanelListFactory::make_panels() const{
    std::vector<PanelEntry> ret;
    
    ret.emplace_back("---- Settings ----");
    ret.emplace_back(make_OptionsPanel<GameSettingsPanel>());

    ret.emplace_back("---- Story ----");
    ret.emplace_back(make_SingleSwitchProgram<AutoStory>());

    //  AIPlaysAll: Claude plays toward a goal the user writes down. Here
    //  with the routines of the AutoStory; the other lists have the one of
    //  AIPlaysAll/ClaudePlays.
    ret.emplace_back("---- AI ----");
    ret.emplace_back(make_SingleSwitchProgram<ClaudePlays>());
    //  Which AI plays best: short tasks from the same moment, in the built-in mGBA.
    ret.emplace_back(make_SingleSwitchProgram<AiComparison>());

    //  AIPlaysAll's own programs that have not been tested on a console
    //  yet (PanelQualityStanding::EXPERIMENTAL).
    ret.emplace_back("---- Experimental ----");
    ret.emplace_back(make_SingleSwitchProgram<LevelTrainer>());
    //  AIPlaysAll: the same trainers again and again, for money and levels.
    ret.emplace_back(make_SingleSwitchProgram<VsSeekerTrainer>());
    //  AIPlaysAll: before Brock, every Pokemon that can be had by then.
    ret.emplace_back(make_SingleSwitchProgram<OakChallenge>());
    ret.emplace_back(make_SingleSwitchProgram<EggBreeder>());
    ret.emplace_back(make_SingleSwitchProgram<BoxNamer>());
    ret.emplace_back(make_SingleSwitchProgram<InputTimingTest>());
    ret.emplace_back(make_MultiSwitchProgram<TradeBetweenSwitches>());

    ret.emplace_back("---- Farming ----");
    ret.emplace_back(make_SingleSwitchProgram<NuggetBridgeFarmer>());
    ret.emplace_back(make_SingleSwitchProgram<SlotMachineFarmer>());
    ret.emplace_back(make_SingleSwitchProgram<PickupFarmer>());
    ret.emplace_back(make_SingleSwitchProgram<EvTrainer>());
    ret.emplace_back(make_SingleSwitchProgram<HeldItemFarmerSafariZone>());
    ret.emplace_back(make_SingleSwitchProgram<ItemDuplication>());
    ret.emplace_back(make_SingleSwitchProgram<EliteFourFarmer>());

    //ret.emplace_back("---- General ----");

    ret.emplace_back("---- Shiny Hunting  ----");
    ret.emplace_back(make_SingleSwitchProgram<GiftReset>());
    ret.emplace_back(make_SingleSwitchProgram<LegendaryReset>());
    ret.emplace_back(make_SingleSwitchProgram<LegendaryRunAway>());
    ret.emplace_back(make_SingleSwitchProgram<ShinyHuntFishing>());
    ret.emplace_back(make_SingleSwitchProgram<ShinyHuntOverworld>());
    //  AIPlaysAll: without walking, by Sweet Scent or turning in place (also in the Safari Zone).
    ret.emplace_back(make_SingleSwitchProgram<ShinyHuntSweetScent>());
    //  AIPlaysAll: one rare species, with a Repel that keeps the common ones away.
    ret.emplace_back(make_SingleSwitchProgram<ShinyHuntRepel>());
    //  AIPlaysAll: the wild Pokemon in the rocks that Rock Smash breaks.
    ret.emplace_back(make_SingleSwitchProgram<ShinyHuntRockSmash>());
    //  AIPlaysAll: joins the Safari Game itself, and hunts there without using up its steps.
    ret.emplace_back(make_SingleSwitchProgram<ShinyHuntSafariZone>());
    ret.emplace_back(make_SingleSwitchProgram<PrizeCornerReset>());
    //  AIPlaysAll: what was met and caught, and the wish list of the hunts.
    ret.emplace_back(make_OptionsPanel<GoalsAndCatches>());

    ret.emplace_back("---- RNG Manipulation  ----");
    //  AIPlaysAll: new games until the Trainer ID is the one you want.
    ret.emplace_back(make_SingleSwitchProgram<TrainerIdFinder>());
    ret.emplace_back(make_SingleSwitchProgram<RngHelper>());
    ret.emplace_back(make_SingleSwitchProgram<SidHelper>());
    //  AIPlaysAll: the SID of a save that is already there, from one shiny.
    ret.emplace_back(make_SingleSwitchProgram<SidFinder>());
    ret.emplace_back(make_SingleSwitchProgram<StarterRng>());
    ret.emplace_back(make_SingleSwitchProgram<GiftRng>());
    ret.emplace_back(make_SingleSwitchProgram<StaticRng>());
    ret.emplace_back(make_SingleSwitchProgram<WildRng>());
    ret.emplace_back(make_SingleSwitchProgram<RoamingLegendaryRng>());
    ret.emplace_back(make_SingleSwitchProgram<EggRng>());

    if (IS_BETA_VERSION || STATIC_GLOBALS.DEVELOPER_MODE){
        ret.emplace_back("---- Untested/Beta/WIP ----");
        ret.emplace_back(make_SingleSwitchProgram<BoxSorter>());
        ret.emplace_back(make_SingleSwitchProgram<BoxSorterLivingDex>());
    }

    if (STATIC_GLOBALS.DEVELOPER_MODE){
        ret.emplace_back("---- Developer Tools ----");
        ret.emplace_back(make_SingleSwitchProgram<SoundListener>());
        ret.emplace_back(make_SingleSwitchProgram<ReadStats>());
        ret.emplace_back(make_SingleSwitchProgram<ReadBattleLevelUp>());
        ret.emplace_back(make_SingleSwitchProgram<ReadTrainerId>());
        ret.emplace_back(make_SingleSwitchProgram<ReadEncounter>());
        ret.emplace_back(make_SingleSwitchProgram<ReadBoxInfo>());
        ret.emplace_back(make_SingleSwitchProgram<SafariOptimalActionTest>());
        ret.emplace_back(make_SingleSwitchProgram<TestPartyInference>());
    }

    return ret;
}




}
}
}
