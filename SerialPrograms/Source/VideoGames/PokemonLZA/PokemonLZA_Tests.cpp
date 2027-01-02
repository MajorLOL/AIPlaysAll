/*  Pokemon LZA Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Inference/Donuts/PokemonLZA_DonutBerriesDetector.h"
#include "Inference/Donuts/PokemonLZA_FlavorPowerScreenDetector.h"
#include "Inference/PokemonLZA_AlertEyeDetector.h"
#include "Inference/Boxes/PokemonLZA_BoxDetection.h"
#include "Inference/Boxes/PokemonLZA_BoxInfoDetector.h"
#include "Inference/PokemonLZA_ButtonDetector.h"
#include "Inference/Map/PokemonLZA_DirectionArrowDetector.h"
#include "Inference/PokemonLZA_DialogDetector.h"
#include "Inference/PokemonLZA_WeatherDetector.h"
#include "Inference/PokemonLZA_HyperspaceCalorieDetector.h"
#include "Inference/PokemonLZA_MainMenuDetector.h"
#include "Inference/Map/PokemonLZA_MapDetector.h"
#include "Inference/Map/PokemonLZA_MapIconDetector.h"
#include "Inference/PokemonLZA_Inference_Tests.h"
#include "Inference/Map/PokemonLZA_DistortionReader_Tests.h"
#include "Inference/PokemonLZA_OverworldPartySelectionDetector.h"
#include "Inference/PokemonLZA_PartyBarDetector.h"
#include "Inference/PokemonLZA_SelectionArrowDetector.h"
#include "Inference/PokemonLZA_SurveyReader_Tests.h"
#include "Programs/AutoStory/PokemonLZA_AutoStory_Tests.h"
#include "Programs/Farming/PokemonLZA_RoyaleRun_Tests.h"
#include "Programs/MysteryGift/PokemonLZA_GiftCode_Tests.h"
#include "Programs/MysteryGift/PokemonLZA_MysteryGift_Tests.h"
#include "Programs/MysteryGift/PokemonLZA_ProfileClaims_Tests.h"
#include "Programs/NonShinyHunting/PokemonLZA_NewSpeciesSearch_Tests.h"
#include "Programs/Pilot/PokemonLZA_HyperspaceSurvey_Tests.h"
#include "Programs/Pilot/PokemonLZA_Lumiose_Tests.h"
#include "Programs/Pilot/PokemonLZA_Pilot_Tests.h"
#include "Programs/PokemonLZA_DonutMaking_Tests.h"
#include "Programs/PokemonLZA_Programs_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{



void add_tests(UnitTestDatabase& database){
    add_tests_AlertEyeDetector(database);
    add_tests_BoxCellInfoDetector(database);
    add_tests_BoxDexNumberBounds(database);
    add_tests_ButtonDetector(database);
    add_tests_DirectionArrowDetector(database);
    add_tests_DialogDetector(database);
    add_tests_WeatherDetector(database);
    add_tests_DonutBerriesReader(database);
    add_tests_FlavorPowerScreenDetector(database);
    add_tests_HyperspaceCalorieDetector(database);
    add_tests_MainMenuDetector(database);
    add_tests_MapDetector(database);
    add_tests_MapIconDetector(database);
    add_tests_OverworldPartySelectionDetector(database);
    add_tests_PartyBarDetector(database);
    add_tests_SelectionArrowDetector(database);
    add_tests_InferenceLogic(database);
    add_tests_InferenceImage(database);
    add_tests_AutoStoryLogic(database);
    add_tests_AutoStoryImage(database);
    add_tests_Pilot(database);
    add_tests_Lumiose(database);
    add_tests_SurveyReader(database);
    add_tests_DistortionReader(database);
    add_tests_HyperspaceSurvey(database);
    add_tests_DonutMaking(database);
    add_tests_RoyaleRun(database);
    add_tests_NewSpeciesSearch(database);
    add_tests_MysteryGift(database);
    add_tests_GiftCode(database);
    add_tests_ProfileClaims(database);
    add_tests_Programs(database);

}



}
}
}
