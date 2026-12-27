/*  AIPlaysAll AI Plays: how a session ended, for everyone who is told
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A session that ends without its goal ends the program like one that reached
 *  it: nothing went wrong, so there is no error. The list of the runs then
 *  said "Done", and the notification "Program Finished". These say what it was.
 *
 *  No Qt in this header: programs of the games include it.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_Ending_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_Ending_H

#include "ClaudePlays_Engine.h"

namespace PokemonAutomation{

class ProgramEnvironment;
class EventNotificationOption;

namespace AIPlaysAll{
namespace ClaudePlays{


//  For the panel "Runs" and the message to Discord, from the program's own
//  thread: the goal was not reached. (Nothing for one that was.)
void note_ending(const Ending& ending);

//  That, and the program's notification that it is over.
void send_ending(ProgramEnvironment& env, EventNotificationOption& finished, const Ending& ending);


}
}
}
#endif
