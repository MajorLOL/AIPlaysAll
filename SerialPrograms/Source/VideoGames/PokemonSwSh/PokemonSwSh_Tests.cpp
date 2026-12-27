/*  Pokemon Sword/Shield Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "VideoGames/PokemonSwSh/Commands/PokemonSwSh_Commands_Camera.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_DialogBoxDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_DialogTriangleDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_BoxCursorFinder.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_BoxGenderDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_BoxScreenReader.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_BoxShinySymbolDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_DialogMenuDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_MainMenuDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_MenuRowReader.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_MarkReader.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_YCommDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_SelectionArrowFinder.h"
#include "VideoGames/PokemonSwSh/MaxLair/Framework/PokemonSwSh_MaxLair_State_Tests.h"
#include "VideoGames/PokemonSwSh/MaxLair/Inference/PokemonSwSh_MaxLair_Detect_BattleMenu.h"
#include "VideoGames/PokemonSwSh/MaxLair/Program/PokemonSwSh_MaxLair_Run_EnterLobby.h"
#include "VideoGames/PokemonSwSh/Options/PokemonSwSh_WattTraderItems.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_BoxNavigation.h"
#include "VideoGames/PokemonSwSh/Programs/AutoStory/PokemonSwSh_AutoStory_Tests.h"
#include "VideoGames/PokemonSwSh/Programs/General/PokemonSwSh_BoxShinyFinder.h"
#include "VideoGames/PokemonSwSh/Programs/General/PokemonSwSh_DiggingDuo.h"
#include "VideoGames/PokemonSwSh/Programs/General/PokemonSwSh_MassAttachItems.h"
#include "VideoGames/PokemonSwSh/Programs/NonShinyHunting/PokemonSwSh_StatsResetCheck.h"
#include "VideoGames/PokemonSwSh/Programs/Battles/PokemonSwSh_Battles_Tests.h"
#include "VideoGames/PokemonSwSh/Programs/RNG/PokemonSwSh_BasicRNG_Tests.h"
#include "VideoGames/PokemonSwSh/Programs/RNG/PokemonSwSh_OverworldRNG_Tests.h"
#include "PokemonSwSh_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{



void add_tests(UnitTestDatabase& database){
    NintendoSwitch::PokemonSwSh::add_tests_DialogBoxDetector(database);
    NintendoSwitch::PokemonSwSh::add_tests_DialogTriangleDetector(database);
    NintendoSwitch::PokemonSwSh::add_tests_BoxGenderDetector(database);
    NintendoSwitch::PokemonSwSh::add_tests_BoxShinySymbolDetector(database);
    NintendoSwitch::PokemonSwSh::add_tests_PartyMenuDetector(database);
    NintendoSwitch::PokemonSwSh::add_tests_YCommDetector(database);
    NintendoSwitch::PokemonSwSh::add_tests_SelectionArrowFinder(database);
    NintendoSwitch::PokemonSwSh::add_tests_CameraStick(database);
    NintendoSwitch::PokemonSwSh::add_tests_MarkReader(database);
    NintendoSwitch::PokemonSwSh::add_tests_StatsResetCheck(database);
    NintendoSwitch::PokemonSwSh::MaxLairInternal::add_tests_MaxLairBattleMenuDetector(database);
    NintendoSwitch::PokemonSwSh::MaxLairInternal::add_tests_MaxLairEnterLobbyOrePrompt(database);
    NintendoSwitch::PokemonSwSh::MaxLairInternal::add_tests_MaxLairBossState(database);
    NintendoSwitch::PokemonSwSh::add_tests_AutoStory(database);
    NintendoSwitch::PokemonSwSh::add_tests_Battles(database);
    NintendoSwitch::PokemonSwSh::add_tests_BasicRNG(database);
    NintendoSwitch::PokemonSwSh::add_tests_OverworldRNG(database);
    //  AIPlaysAll: the boxes, the Watt Trader and the Digging Duo.
    NintendoSwitch::PokemonSwSh::add_tests_BoxCursorFinder(database);
    NintendoSwitch::PokemonSwSh::add_tests_BoxScreenReader(database);
    NintendoSwitch::PokemonSwSh::add_tests_BoxNavigation(database);
    NintendoSwitch::PokemonSwSh::add_tests_BoxShinyFinder(database);
    NintendoSwitch::PokemonSwSh::add_tests_MassAttachItems(database);
    NintendoSwitch::PokemonSwSh::add_tests_DialogMenuDetector(database);
    NintendoSwitch::PokemonSwSh::add_tests_MenuRowReader(database);
    NintendoSwitch::PokemonSwSh::add_tests_WattTraderItems(database);
    NintendoSwitch::PokemonSwSh::add_tests_DiggingDuo(database);
}



}
}
}
