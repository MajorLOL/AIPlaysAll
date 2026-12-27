/*  Wild Hunt
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_BattleDialogs.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Navigation.h"
#include "AIPlaysAll/AIPlaysAll_Gen3Wild.h"
#include "AIPlaysAll/AIPlaysAll_ShinyClip.h"
#include "PokemonFRLG_WildHunt.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


WildHunt::WildHunt(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    std::string program,
    SpeciesTallyOption& tally, AIPlaysAll::HuntPaceOption& pace,
    EventNotificationOption& notification_status,
    EventNotificationOption& notification_shiny
)
    : m_env(env)
    , m_context(context)
    , m_program(std::move(program))
    , m_tally(tally)
    , m_pace(env, pace, notification_status)
    , m_status(notification_status)
    , m_shiny(notification_shiny)
{
    m_tally.start(env.console, context.controller());
    env.update_stats();
}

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

bool WildHunt::pass_by(){
    if (m_tally.wants(m_seen.slug)){
        return false;
    }
    //  The game's memory is certain.
    if (m_seen.memory){
        return true;
    }
    for (int c = 0; c < 2; c++){
        pbf_wait(m_context, 400ms);
        m_context.wait_for_all_requests();
        const std::string again = m_tally.read_again(m_env.console);
        if (again != m_seen.slug){
            m_env.log(
                "The species is not certain: \"" + m_seen.slug + "\", then \"" + again + "\". Stopping for it.",
                COLOR_ORANGE
            );
            return false;
        }
    }
    return true;
}

void WildHunt::passed(){
    m_pace.looked(false);
    m_env.update_stats();
}

bool WildHunt::met(bool shiny, const std::function<void()>& before_clip){
    if (!shiny){
        m_seen = m_tally.count(m_env.console, m_context.controller(), false);
        m_pace.looked(false, m_seen.slug);
        m_env.update_stats();
        return false;
    }

    //  Its sound comes before its box with the name.
    bool readable = true;
    if (m_tally.picks_species()){
        readable = go_to_battle_menu();
    }else if (m_tally.enabled()){
        AdvanceBattleDialogWatcher appeared(COLOR_YELLOW);
        m_context.wait_for_all_requests();
        wait_until(m_env.console, m_context, 8000ms, {appeared});
    }
    m_seen = m_tally.count(m_env.console, m_context.controller(), true);
    m_pace.looked(true, m_seen.slug);
    m_env.update_stats();

    std::vector<std::pair<std::string, std::string>> fields{{"Hunt:", m_pace.result()}};
    if (m_seen.memory){
        fields.emplace_back("Pokémon:", AIPlaysAll::gen3_details(*m_seen.memory));
    }

    if (m_tally.picks_species() && readable && pass_by()){
        m_env.log("A shiny " + m_seen.name + ", which is not one to stop for. The hunt goes on.", COLOR_BLUE);
        m_status.reset_rate_limit();
        send_program_notification(
            m_env, m_status,
            COLOR_YELLOW,
            "A shiny that is not on your list: the hunt goes on.",
            AIPlaysAll::shiny_found_fields(m_seen.name, std::move(fields)), "",
            m_env.console.video().snapshot()
        );
        return false;
    }

    AIPlaysAll::send_shiny_found(
        m_env, m_env.console, m_shiny, m_program, m_seen.name, std::move(fields), before_clip
    );
    return true;
}



}
}
}
