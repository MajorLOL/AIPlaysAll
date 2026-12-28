/*  Wild Hunt
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "VideoGames/PokemonRSE/Inference/PokemonRSE_FoeNameReader.h"
#include "VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_BattleDialogs.h"
#include "PokemonRSE_WildHunt.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


SpeciesTallyOption::SpeciesTallyOption()
    : AIPlaysAll::SpeciesTallyOption("PokemonRSE", foe_name_languages())
{}

std::string SpeciesTallyOption::read_species(ConsoleHandle& console, Language language) const{
    const VideoSnapshot screen = console.video().snapshot();
    return screen ? read_foe_species(language, screen) : std::string();
}


bool WildHunt::go_to_battle_menu(){
    BattleMenuWatcher battle_menu(COLOR_RED);
    m_context.wait_for_all_requests();
    //  "Wild X appeared!" waits for a button, "Go! Y!" does not. B does nothing
    //  in the menu.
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
    //  The boxes stand still and the name is there in full, as after
    //  handle_encounter().
    pbf_wait(m_context, 1000ms);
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
