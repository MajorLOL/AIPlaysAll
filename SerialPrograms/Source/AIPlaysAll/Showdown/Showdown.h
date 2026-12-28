/*  AIPlaysAll Pokemon Showdown (the tile and its program)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Pokemon Showdown is a simulator of Pokemon battles in the browser: no console, no
 *  capture card. The program "Battle AI" plays there under a name of its own, over the
 *  network: on a server that the user runs, or on the official site with an account that
 *  is registered there as a bot (without that a bot is banned; see docs/SHOWDOWN.md).
 *
 *    - Showdown_WebSocket.h    the connection;
 *    - Showdown_Client.h       the login, the challenges and the battles;
 *    - Showdown_Team.h         a team, as text and as the server wants it;
 *    - Showdown_Player.h       what to choose;
 *    - Showdown_Helper.h       an AI that helps to choose.
 *
 *  Experimental.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Showdown_H
#define PokemonAutomation_AIPlaysAll_Showdown_H

#include <memory>
#include <string>
#include <vector>
#include "CommonFramework/Panels/PanelList.h"

namespace PokemonAutomation{
    class ComputerProgramInstance;
    class UnitTestDatabase;
namespace AIPlaysAll{
namespace Showdown{


//  With the accented letter of the series' name.
std::string list_name();

class ShowdownList : public PanelListDescriptor{
public:
    ShowdownList();

protected:
    virtual std::vector<PanelEntry> make_panels() const override;
};

//  The page of the program (for the tests).
std::unique_ptr<ComputerProgramInstance> make_battle_ai();

void add_tests_Showdown(UnitTestDatabase& database);


}
}
}
#endif
