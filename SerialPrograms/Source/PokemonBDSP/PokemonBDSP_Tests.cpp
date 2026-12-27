/*  Pokemon BDSP Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Inference/PokemonBDSP_DexListDetector.h"
#include "Inference/PokemonBDSP_DialogDetector.h"
#include "Inference/PokemonBDSP_ItemWheelDetector.h"
#include "Inference/PokemonBDSP_MenuCursorDetector.h"
#include "Inference/PokemonBDSP_MenuDetector.h"
#include "Inference/PokemonBDSP_RadarPatches_Tests.h"
#include "Inference/PokemonBDSP_SummaryReader.h"
#include "Programs/Farming/PokemonBDSP_BattleTower_Tests.h"
#include "Programs/PokemonBDSP_SmallPrograms_Tests.h"
#include "Programs/RngManipulation/PokemonBDSP_StaticSpots_Tests.h"
#include "Programs/ShinyHunting/PokemonBDSP_RadarPlan_Tests.h"
#include "Programs/Underground/PokemonBDSP_Underground_Tests.h"
#include "Rng/PokemonBDSP_BlinkRecovery_Tests.h"
#include "Rng/PokemonBDSP_SidSearch_Tests.h"
#include "Rng/PokemonBDSP_TrainerIdSearch_Tests.h"
#include "PokemonBDSP_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{



void add_tests(UnitTestDatabase& database){
    add_tests_DexListDetector(database);
    add_tests_DialogDetector(database);
    add_tests_ItemWheelDetector(database);
    add_tests_MenuCursorDetector(database);
    add_tests_MenuDetector(database);
    add_tests_SummaryReader(database);
    add_tests_BlinkRecovery(database);
    add_tests_SidSearch(database);
    add_tests_TrainerIdSearch(database);
    add_tests_StaticSpots(database);
    add_tests_SmallPrograms(database);
    add_tests_BattleTower(database);
    add_tests_RadarPatches(database);
    add_tests_RadarPlan(database);
    add_tests_Underground(database);
}



}
}
}
