/*  Pokemon RSE Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_DialogDetector.h"
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_StartMenuDetector.h"
#include "VideoGames/PokemonRSE/Inference/PokemonRSE_DigitReader.h"
#include "VideoGames/PokemonRSE/Inference/PokemonRSE_DrawnScreens_Tests.h"
#include "VideoGames/PokemonRSE/Inference/PokemonRSE_StatsReader.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryBattle_Tests.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryPicture_Tests.h"
#include "VideoGames/PokemonRSE/Programs/RngManipulation/PokemonRSE_EggCore.h"
#include "VideoGames/PokemonRSE/Programs/RngManipulation/PokemonRSE_EggTiming.h"
#include "VideoGames/PokemonRSE/Programs/Farming/PokemonRSE_BerryBlender_Tests.h"
#include "VideoGames/PokemonRSE/Programs/RngManipulation/PokemonRSE_Lottery_Tests.h"
#include "VideoGames/PokemonRSE/Programs/RngManipulation/PokemonRSE_Rng_Tests.h"
#include "VideoGames/PokemonRSE/Programs/RngManipulation/PokemonRSE_TrainerIds.h"
#include "VideoGames/PokemonRSE/Inference/PokemonRSE_EggSummaryReader.h"
#include "VideoGames/PokemonRSE/Inference/PokemonRSE_FoeNameReader.h"
#include "VideoGames/PokemonRSE/Programs/Farming/PokemonRSE_LevelTrainer.h"
#include "VideoGames/PokemonRSE/Programs/Farming/PokemonRSE_LightBallLogic.h"
#include "VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_EggHuntRoute.h"
#include "VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_EggHunt_Tests.h"
#include "VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_RoamerLogic.h"
#include "VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_RockSmashRoute.h"
#include "PokemonRSE_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


void add_tests(UnitTestDatabase& database){
    add_tests_SelectionDialogDetector(database);
    add_tests_ConfirmSlotDetector(database);
    add_tests_StartMenuDetector(database);
    add_tests_StartMenuSlotDetector(database);
    //  AIPlaysAll: fishing, and the message of a dry battery.
    add_tests_drawn_screens(database);
    //  AIPlaysAll: the battles and the pictures of the story.
    add_tests_auto_story_battle(database);
    add_tests_auto_story_picture(database);
    //  AIPlaysAll: the RNG programs.
    add_tests_rng(database);
    add_tests_DigitReader(database);
    add_tests_StatsReader(database);
    add_tests_TrainerIds(database);
    add_tests_EggCore(database);
    add_tests_EggTiming(database);
    //  AIPlaysAll: the Berry Blender.
    add_tests_berry_blender(database);
    //  AIPlaysAll: the lottery.
    add_tests_lottery(database);
    //  AIPlaysAll: the shiny hunts with eggs, with Rock Smash and for the roaming Latios or Latias, and the Light Ball farmer.
    add_tests_EggSummaryReader(database);
    add_tests_EggHuntRoute(database);
    add_tests_EggHunt(database);
    add_tests_RockSmashRoute(database);
    add_tests_RoamerReset(database);
    add_tests_FoeNameReader(database);
    add_tests_LevelTrainer(database);
    add_tests_LightBallFarmer(database);
}


}
}
}
