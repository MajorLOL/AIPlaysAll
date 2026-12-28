/*  AIPlaysAll Wild Hunt
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "AIPlaysAll_Gen3Wild.h"
#include "AIPlaysAll_ShinyClip.h"
#include "AIPlaysAll_WildHunt.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;


WildHunt::WildHunt(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    std::string program,
    SpeciesTallyOption& tally, HuntPaceOption& pace,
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
        wait_for_box();
    }
    m_seen = m_tally.count(m_env.console, m_context.controller(), true);
    m_pace.looked(true, m_seen.slug);
    m_env.update_stats();

    std::vector<std::pair<std::string, std::string>> fields{{"Hunt:", m_pace.result()}};
    if (m_seen.memory){
        fields.emplace_back("Pokémon:", gen3_details(*m_seen.memory));
    }

    if (m_tally.picks_species() && readable && pass_by()){
        m_env.log("A shiny " + m_seen.name + ", which is not one to stop for. The hunt goes on.", COLOR_BLUE);
        m_status.reset_rate_limit();
        send_program_notification(
            m_env, m_status,
            COLOR_YELLOW,
            "A shiny that is not on your list: the hunt goes on.",
            shiny_found_fields(m_seen.name, std::move(fields)), "",
            m_env.console.video().snapshot()
        );
        return false;
    }

    send_shiny_found(
        m_env, m_env.console, m_shiny, m_program, m_seen.name, std::move(fields), before_clip
    );
    return true;
}



}
}
