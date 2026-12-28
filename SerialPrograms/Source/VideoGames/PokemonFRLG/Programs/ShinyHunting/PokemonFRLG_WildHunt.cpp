/*  Wild Hunt
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_BattleDialogs.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Navigation.h"
#include "PokemonFRLG_WildHunt.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


bool WildHunt::go_to_battle_menu(){
    BattleMenuWatcher battle_menu(COLOR_RED);
    m_context.wait_for_all_requests();
    const int ret = run_until<ProControllerContext>(
        m_env.console, m_context,
        [](ProControllerContext& context){
            for (int c = 0; c < 25; c++){
                pbf_press_button(context, BUTTON_B, 200ms, 1300ms);
            }
        },
        {battle_menu}
    );
    if (ret != 0){
        m_env.log("The battle menu did not come after the shiny.", COLOR_RED);
        return false;
    }
    //  The boxes stand still and the name is there in full.
    pbf_wait(m_context, 500ms);
    m_context.wait_for_all_requests();
    return true;
}

void WildHunt::wait_for_box(){
    AdvanceBattleDialogWatcher appeared(COLOR_YELLOW);
    m_context.wait_for_all_requests();
    wait_until(m_env.console, m_context, 8000ms, {appeared});
}



}
}
}
