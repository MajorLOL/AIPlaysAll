/*  Pokemon FRLG Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <fstream>
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/StaticGlobals.h"
#include "Inference/Box/PokemonFRLG_BoxCellOccupiedDetector.h"
#include "Inference/Box/PokemonFRLG_BoxCellReader.h"
#include "Inference/Box/PokemonFRLG_BoxGenderReader.h"
#include "Inference/Box/PokemonFRLG_BoxSelectionModeDetector.h"
#include "Inference/Dialogs/PokemonFRLG_BattleDialogs.h"
#include "Inference/Dialogs/PokemonFRLG_DialogDetector.h"
#include "Inference/Dialogs/PokemonFRLG_PrizeSelectDetector.h"
#include "Inference/Map/PokemonFRLG_PokemonLeagueDetectors.h"
#include "Inference/Menus/PokemonFRLG_BagDetector.h"
#include "Inference/Menus/PokemonFRLG_PartyEmptySlotDetector.h"
#include "Inference/Menus/PokemonFRLG_PartyHeldItemDetector.h"
#include "Inference/Menus/PokemonFRLG_PartyMenuDetector.h"
#include "Inference/Menus/PokemonFRLG_SummaryDetector.h"
#include "Inference/Menus/PokemonFRLG_SummaryKindReader.h"
#include "Inference/PokemonFRLG_BallReader.h"
#include "Inference/PokemonFRLG_BattleLevelUpReader.h"
#include "Inference/PokemonFRLG_BattleSelectionArrowDetector.h"
#include "Inference/PokemonFRLG_NamingScreenText_Tests.h"
#include "Inference/PokemonFRLG_PartyLevelUpReader.h"
#include "Inference/PokemonFRLG_PokemonSpriteReader.h"
#include "Inference/PokemonFRLG_ShinyColorReader.h"
#include "Inference/PokemonFRLG_ShinySymbolDetector.h"
#include "Inference/PokemonFRLG_StatsReader.h"
#include "Inference/PokemonFRLG_SummaryNumberReader.h"
#include "Inference/PokemonFRLG_TrainerIdReader.h"
#include "Inference/PokemonFRLG_TypeReader.h"
#include "Inference/PokemonFRLG_WildEncounterReader.h"
#include "Programs/AutoStory/PokemonFRLG_AutoStoryReaders_Tests.h"
#include "Programs/AutoStory/PokemonFRLG_AutoStorySceneText.h"
#include "Programs/BoxOrganization/PokemonFRLG_BoxSorter_Tests.h"
#include "Programs/ClaudePlays/PokemonFRLG_AiTrials.h"
#include "Programs/ClaudePlays/PokemonFRLG_ClaudeAdvice.h"
#include "Programs/ClaudePlays/PokemonFRLG_ClaudeBattle.h"
#include "Programs/ClaudePlays/PokemonFRLG_ClaudeChallenge.h"
#include "Programs/Farming/PokemonFRLG_EggBreeder_Tests.h"
#include "Programs/Farming/PokemonFRLG_LevelTrainer_Tests.h"
#include "Programs/Farming/PokemonFRLG_SlotMachine_Tests.h"
#include "Programs/Farming/PokemonFRLG_VsSeekerTrainer_Tests.h"
#include "Programs/Farming/PokemonFRLG_OakChallenge_Tests.h"
#include "Programs/RngManipulation/PokemonFRLG_RngFishing_Tests.h"
#include "Programs/RngManipulation/PokemonFRLG_RngLoop_Tests.h"
#include "Programs/RngManipulation/PokemonFRLG_RngPlanTracker_Tests.h"
#include "Programs/RngManipulation/PokemonFRLG_RngTargetSearch_Tests.h"
#include "Programs/RngManipulation/PokemonFRLG_ShinyEggPlan_Tests.h"
#include "Programs/RngManipulation/PokemonFRLG_SidSearch_Tests.h"
#include "Programs/RngManipulation/PokemonFRLG_TrainerIdTiming_Tests.h"
#include "Programs/ShinyHunting/PokemonFRLG_RepelSpots.h"
#include "Programs/ShinyHunting/PokemonFRLG_GoalsAndCatches.h"
#include "Programs/ShinyHunting/PokemonFRLG_RockSmashSpots.h"
#include "Programs/ShinyHunting/PokemonFRLG_SafariSpots.h"
#include "Programs/ShinyHunting/PokemonFRLG_ShinyHunt-Repel.h"
#include "Programs/ShinyHunting/PokemonFRLG_ShinyHunt-RockSmash.h"
#include "Programs/ShinyHunting/PokemonFRLG_ShinyHunt-SafariZone.h"
#include "Programs/ShinyHunting/PokemonFRLG_SummaryReport.h"
#include "AIPlaysAll/AIPlaysAll_TurnInPlace.h"
//  AIPlaysAll: readers taken from dayfine's fork (MIT), with their tests.
#include "Inference/Box/PokemonFRLG_PcScreenReader.h"
#include "Inference/Menus/PokemonFRLG_ItemListReader.h"
#include "Inference/Menus/PokemonFRLG_MoneyBoxReader.h"
#include "Programs/AutoStory/PokemonFRLG_AutoStoryShopping.h"
#include "Programs/AutoStory/PokemonFRLG_AutoStoryShown.h"
#include "Inference/Menus/PokemonFRLG_OptionMenuReader.h"
#include "Inference/Menus/PokemonFRLG_PartyMemberMenuReader.h"
#include "Inference/Menus/PokemonFRLG_SaveCardReader.h"
#include "Inference/Menus/PokemonFRLG_SummaryMovesReader.h"
#include "Inference/Menus/PokemonFRLG_TeachScreenReader.h"
#include "Inference/Menus/PokemonFRLG_TradeScreenReader.h"
#include "Inference/PokemonFRLG_BattleTextBoxDetector.h"
#include "Overworld/PokemonFRLG_PokemonCenterFloorReader.h"
#include "Programs/Trading/PokemonFRLG_DirectCornerReader.h"
#include "Programs/Trading/PokemonFRLG_TradePlan.h"
#include "Tests/TestUtils.h"

#include "PokemonFRLG_Tests.h"
namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


void add_tests(UnitTestDatabase& database){
    add_tests_AdvanceWhiteDialogDetector(database);
    add_tests_AdvanceBattleDialogDetector(database);
    add_tests_AiTrials(database);
    add_tests_AutoStoryReaders(database);
    add_tests_AutoStorySceneText(database);
    add_tests_BagDetector(database);
    add_tests_BallReader(database);
    add_tests_BattleLevelUpReader(database);
    add_tests_BattleMenuDetector(database);
    add_tests_BattleMoveSelectionArrow(database);
    add_tests_BattleSpriteReader(database);
    add_tests_BoxCellOccupiedDetector(database);
    add_tests_BoxCellReader(database);
    add_tests_BoxGenderReader(database);
    add_tests_BoxSelectionModeDetector(database);
    add_tests_BoxSorter(database);
    add_tests_ClaudeAdvice(database);
    add_tests_ClaudeBattle(database);
    add_tests_ClaudeChallenge(database);
    add_tests_EggBreeder(database);
    add_tests_LevelTrainer(database);
    add_tests_VsSeekerTrainer(database);
    add_tests_OakChallenge(database);
    add_tests_EliteFourRoomDetector(database);
    add_tests_HallOfFameSavingDetector(database);
    add_tests_NamingScreenText(database);
    add_tests_PartyEmptySlotDetector(database);
    add_tests_PartyHeldItemDetector(database);
    add_tests_PartyLevelUpReader(database);
    add_tests_PartyMenuDetector(database);
    add_tests_PrizeSelectDetector(database);
    add_tests_RepelSpots(database);
    add_tests_ShinyHuntRepel(database);
    add_tests_RockSmashSpots(database);
    add_tests_ShinyHuntRockSmash(database);
    add_tests_SafariSpots(database);
    add_tests_ShinyHuntSafariZone(database);
    add_tests_GoalsAndCatches(database);
    add_tests_SummaryReport(database);
    AIPlaysAll::add_tests_TurnInPlace(database);
    add_tests_RngPlanTracker(database);
    add_tests_RngFishing(database);
    add_tests_RngLoop(database);
    add_tests_RngTargetSearch(database);
    add_tests_PartySlotDetector(database);
    add_tests_SidSearch(database);
    add_tests_StatsReader(database);
    add_tests_SummaryNumberReader(database);
    add_tests_SelectionDialogDetector(database);
    add_tests_ShinyColorReader(database);
    add_tests_ShinyEggPlan(database);
    add_tests_ShinySymbolDetector(database);
    add_tests_SlotMachine(database);
    add_tests_SummaryDetector(database);
    add_tests_SummaryKindReader(database);
    add_tests_SummarySpriteReader(database);
    add_tests_TrainerIdReader(database);
    add_tests_TrainerIdTiming(database);
    add_tests_TypeReader(database);
    add_tests_WildEncounterReader(database);
    //  AIPlaysAll: readers taken from dayfine's fork (MIT).
    add_tests_BattleTextBoxDetector(database);
    add_tests_ItemListReader(database);
    add_tests_MoneyBoxReader(database);
    add_tests_AutoStoryShopping(database);
    add_tests_auto_story_shown(database);
    add_tests_OptionMenuReader(database);
    add_tests_PartyMemberMenuReader(database);
    add_tests_PcScreenReader(database);
    add_tests_PokemonCenterFloorReader(database);
    add_tests_SaveCardReader(database);
    add_tests_SummaryMovesReader(database);
    add_tests_TeachScreenReader(database);
    //  AIPlaysAll: the trade between two Switches.
    add_tests_TradeScreenReader(database);
    add_tests_DirectCornerReader(database);
    TradePlan::add_tests(database);
}


UnitTestResult check_against_golden_file(
    const std::string& image_path,
    const std::vector<std::string>& labels,
    const std::vector<std::string>& values
){
    if (labels.size() != values.size()){
        return "Error: check_against_golden_file() called with " +
               std::to_string(labels.size()) + " labels for " +
               std::to_string(values.size()) + " values.";
    }
    for (size_t c = 0; c < values.size(); c++){
        if (values[c].empty() || values[c].find_first_of(" \t\r\n") != std::string::npos){
            return "Error: value for \"" + labels[c] + "\" is empty or contains whitespace. "
                   "The golden file cannot represent it.";
        }
    }

    Filesystem::Path file_path(image_path);
    Filesystem::Path golden_path =
            file_path.parent_path() / ("_" + file_path.stem().string() + ".txt");

    if (STATIC_GLOBALS.GENERATE_TEST_GOLDEN_FILES){
        std::ofstream output_file(golden_path.stdpath());
        if (!output_file.is_open()){
            return "Error: cannot open " + golden_path.string() + " for writing.";
        }
        for (const std::string& value : values){
            output_file << value << std::endl;
        }
        return true;
    }

    std::vector<std::string> targets;
    if (!load_slug_list(golden_path.string(), targets)){
        return "Error: cannot load golden file " + golden_path.string() + ".";
    }
    if (targets.size() != values.size()){
        return "Error: golden file " + golden_path.string() + " has " +
               std::to_string(targets.size()) + " values, expected " +
               std::to_string(values.size()) + ".";
    }
    for (size_t c = 0; c < values.size(); c++){
        TEST_RESULT_COMPONENT_EQUAL_STR(values[c], targets[c], labels[c]);
    }
    return true;
}


}
}
}