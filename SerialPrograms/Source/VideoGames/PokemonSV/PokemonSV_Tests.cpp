/*  Pokemon SV Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Inference/PokemonSV_WhiteButtonDetector.h"
#include "Inference/Boxes/PokemonSV_BoxDetection.h"
#include "Inference/Boxes/PokemonSV_BoxEggDetector.h"
#include "Inference/Boxes/PokemonSV_BoxInfoReader.h"
#include "Inference/Map/PokemonSV_MapDetector.h"
#include "Inference/Overworld/PokemonSV_DirectionDetector.h"
#include "Inference/Overworld/PokemonSV_OverworldDetector.h"
#include "Inference/Picnics/PokemonSV_PicnicDetector.h"
#include "Inference/Battles/PokemonSV_NormalBattleMenus.h"
#include "Inference/Battles/PokemonSV_OwnHpReader.h"
#include "Inference/Tera/PokemonSV_TeraCardDetector.h"
#include "Inference/Tera/PokemonSV_TeraSilhouetteReader.h"
#include "Inference/Tera/PokemonSV_TeraTypeReader.h"
#include "Inference/Dialogs/PokemonSV_DialogArrowDetector.h"
#include "Inference/Dialogs/PokemonSV_DialogDetector.h"
#include "Inference/Map/PokemonSV_FastTravelDetector.h"
#include "Inference/Map/PokemonSV_MapMenuDetector.h"
#include "Inference/Map/PokemonSV_MapPokeCenterIconDetector.h"
#include "Inference/Map/PokemonSV_DestinationMarkerDetector.h"
#include "Inference/Map/PokemonSV_OutbreakReader.h"
#include "Inference/PokemonSV_ESPEmotionDetector.h"
#include "Inference/PokemonSV_NewGameScreens.h"
#include "Inference/Picnics/PokemonSV_SandwichIngredientDetector.h"
#include "Inference/Picnics/PokemonSV_SandwichPlateDetector.h"
#include "Inference/Overworld/PokemonSV_LetsGoKillDetector.h"
#include "Inference/Overworld/PokemonSV_SynchroMachineDetector.h"
#include "Inference/Picnics/PokemonSV_SandwichRecipeDetector.h"
#include "Inference/Picnics/PokemonSV_SandwichHandDetector.h"
#include "Inference/ItemPrinter/PokemonSV_ItemPrinterJobsDetector.h"
#include "Options/PokemonSV_TeraRollFilter.h"
#include "Options/PokemonSV_TeraRewardTable.h"
#include "Programs/AutoStory/PokemonSV_AutoStory.h"
#include "Programs/AutoStory/PokemonSV_AutoStoryNewGame.h"
#include "Programs/AutoStory/PokemonSV_AutoStoryRun.h"
#include "Programs/AutoStory/PokemonSV_PaldeaMap.h"
#include "Programs/AutoStory/PokemonSV_StoryCatch.h"
#include "Programs/AutoStory/PokemonSV_StoryKlawf.h"
#include "Programs/AutoStory/PokemonSV_StoryRide.h"
#include "Programs/AutoStory/PokemonSV_StoryLead.h"
#include "Programs/AutoStory/PokemonSV_StoryMoves.h"
#include "Programs/AutoStory/PokemonSV_AutoStory_Segment_10.h"
#include "Programs/AutoStory/PokemonSV_StoryTeam.h"
#include "Programs/AutoStory/PokemonSV_StoryTraining.h"
#include "Programs/AutoStory/PokemonSV_StoryTrainingTrip.h"
#include "Programs/AutoStory/PokemonSV_MenuOptionPath.h"
#include "Programs/AutoStory/PokemonSV_WalkByMap.h"
#include "Programs/Boxes/PokemonSV_BoxSortPlan.h"
#include "Programs/Boxes/PokemonSV_CandyRoutines.h"
#include "Programs/Farming/PokemonSV_BBQTests.h"
#include "Programs/Farming/PokemonSV_BlueberryQuestPlan.h"
#include "Programs/Eggs/PokemonSV_EggAutonomous.h"
#include "Programs/FormHunting/PokemonSV_RememberMove.h"
#include "Programs/FormHunting/PokemonSV_ThreeSegmentDudunsparceFinder.h"
#include "Programs/General/PokemonSV_AttackCheck.h"
#include "Programs/General/PokemonSV_MarkWalker.h"
#include "Programs/General/PokemonSV_SizeChecker.h"
#include "Programs/General/PokemonSV_StatsResetStarter.h"
#include "Programs/ShinyHunting/PokemonSV_OutbreakFinder.h"
#include "Programs/ShinyHunting/PokemonSV_ShinyHunt-MassOutbreak.h"
#include "Programs/TeraRaids/PokemonSV_AutoHostMultiGame.h"
#include "Programs/TeraRaids/PokemonSV_TeraHostRoll.h"
#include "Programs/Trading/PokemonSV_TradeHelper.h"
#include "PokemonSV_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

void add_tests(UnitTestDatabase& database){
    add_tests_WhiteButtonDetector(database);
    add_tests_BoxInfoDetector(database);
    add_tests_BoxEggDetector(database);
    add_tests_BoxInfoReader(database);
    add_tests_TradeHelper(database);
    add_tests_BoxSortPlan(database);
    add_tests_CandyRoutines(database);
    add_tests_RememberMove(database);
    add_tests_ThreeSegmentDudunsparceFinder(database);
    add_tests_DialogArrowDetector(database);
    add_tests_DialogDetector(database);
    add_tests_ESPEmotionDetector(database);
    add_tests_FastTravelDetector(database);
    add_tests_MapDetector(database);
    add_tests_MapMenuDetector(database);
    add_tests_MapPokeCenterIconDetector(database);
    add_tests_DestinationMarkerDetector(database);
    add_tests_OutbreakReader(database);
    add_tests_OutbreakFinder(database);
    add_tests_ShinyHuntMassOutbreak(database);
    add_tests_OverworldDetector(database);
    add_tests_DirectionDetector(database);
    add_tests_PicnicDetector(database);
    add_tests_SandwichIngredientDetector(database);
    add_tests_SandwichPlateDetector(database);
    add_tests_SandwichRecipeDetector(database);
    add_tests_SandwichHandDetector(database);
    add_tests_TeraCardDetector(database);
    add_tests_TeraSilhouetteReader(database);
    add_tests_TeraTypeReader(database);
    add_tests_TeraRollFilter(database);
    add_tests_TeraRewardTable(database);
    add_tests_TeraHostRoll(database);
    add_tests_AutoHostMultiGame(database);
    add_tests_EggAutonomous(database);
    add_tests_ItemPrinterJobsDetector(database);
    add_tests_NormalBattleMenus(database);
    add_tests_OwnHpReader(database);
    add_tests_AttackCheck(database);
    add_tests_MarkWalker(database);
    add_tests_SizeChecker(database);
    add_tests_StatsResetStarter(database);
    add_tests_LetsGoKillDetector(database);
    add_tests_SynchroMachineDetector(database);
    add_tests_MenuOptionPath(database);
    add_tests_NewGameScreens(database);
    add_tests_AutoStoryNewGame(database);
    add_tests_AutoStoryStart(database);
    add_tests_AutoStoryRun(database);
    add_tests_PaldeaMap(database);
    add_tests_StoryCatch(database);
    add_tests_StoryRide(database);
    add_tests_StoryKlawf(database);
    add_tests_StoryLead(database);
    add_tests_StoryMoves(database);
    add_tests_AutoStory_Segment_10(database);
    add_tests_StoryTeam(database);
    add_tests_StoryTraining(database);
    add_tests_StoryTrainingTrip(database);
    add_tests_WalkByMap(database);
    add_tests_BBQ(database);
    add_tests_BlueberryQuestPlan(database);
}



}
}
}
