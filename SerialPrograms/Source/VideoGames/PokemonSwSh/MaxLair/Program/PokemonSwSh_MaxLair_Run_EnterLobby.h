/*  Max Lair Enter Lobby
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_MaxLair_Run_EnterLobby_H
#define PokemonAutomation_PokemonSwSh_MaxLair_Run_EnterLobby_H

#include <memory>
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "VideoGames/PokemonSwSh/MaxLair/Framework/PokemonSwSh_MaxLair_StateMachine.h"
#include "Common/Cpp/TestRunners/UnitTest.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{
namespace MaxLairInternal{


//  Returns an empty image if it doesn't get to the lobby. "ore" has a stop
//  message if that is because of the limit that the player has set.
//  "save_entrance": writes the picture of the entrance to the working folder.
std::shared_ptr<const ImageRGB32> enter_lobby(
    const ProgramInfo& info,
    VideoStream& stream, ProControllerContext& context,
    size_t boss_slot, bool connect_to_internet,
    OreKeeper& ore,
    bool save_entrance = true
);



void add_tests_MaxLairEnterLobbyOrePrompt(UnitTestDatabase& database);



}
}
}
}
#endif
