/*  AIPlaysAll Fate/Grand Order (the programs of the phone)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The game "Fate/Grand Order" is a game of the console "Android phone" (see
 *  AIPlaysAll_PhoneGame.h). Its programs play the way Fate/Grand Automata does
 *  (FGA, MIT, see CREDITS.md): they look for the game's buttons and marks on the
 *  picture of the phone. The small pictures that they look for are FGA's; they
 *  are not in this repository, a program downloads them the first time.
 *
 *  Fate/Grand Order's Terms of Service do not allow automation: use a spare
 *  account.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_FateGrandOrder_H
#define PokemonAutomation_AIPlaysAll_FateGrandOrder_H

#include <memory>
#include "CommonFramework/Panels/PanelList.h"

namespace PokemonAutomation{
    class ComputerProgramInstance;
namespace AIPlaysAll{
namespace FateGrandOrder{


constexpr const char* LIST_NAME = "Fate/Grand Order";

class FateGrandOrderList : public PanelListDescriptor{
public:
    FateGrandOrderList();

protected:
    virtual std::vector<PanelEntry> make_panels() const override;
};

//  How many programs the list has, and the page of Farm a Quest (for the tests).
size_t program_count();
std::unique_ptr<ComputerProgramInstance> make_farm_quest();


}
}
}
#endif
