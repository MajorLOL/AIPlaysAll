/*  AIPlaysAll AI Plays: how a session ended, for everyone who is told
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "AIPlaysAll/AIPlaysAll_RunStats.h"
#include "ClaudePlays_Ending.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


void note_ending(const Ending& ending){
    if (!ending.reached && !ending.unknown){
        RunStats::goal_was_missed(ending.summary);
    }
}

void send_ending(ProgramEnvironment& env, EventNotificationOption& finished, const Ending& ending){
    note_ending(ending);
    if (ending.reached || ending.unknown){
        send_program_finished_notification(env, finished, ending.summary);
        return;
    }
    send_program_notification(
        env, finished,
        COLOR_ORANGE,
        "Program Ended: Goal Not Reached",
        {{"Message:", ending.summary}}, ""
    );
}


}
}
}
