/*  AIPlaysAll: the agent of the Raspberry Pi on the page of the updates
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Each build of AIPlaysAll expects its own version of the agent on the Raspberry Pi of the
 *  phone (NEWEST_AGENT, AIPlaysAll_Mobile.h). Under "Check for updates" in About this part shows
 *  which agent the Pi runs, says so when it is behind, and has a button that updates the Pi to
 *  the agent of this build: POST /v1/update with the commit of the build (the Pi checks that it
 *  is a commit of main and runs it as root, Mobile/agent/aiplaysall-update.sh). Nothing has to
 *  be typed on the Pi. While the Pi works the part asks every few seconds (GET /v1/ping, which
 *  needs no token and no phone, and GET /v1/update for the log) until the new agent answers.
 *
 *  Without a Raspberry Pi in the settings (no phone set up) nothing is added.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PiAgentUpdate_H
#define PokemonAutomation_AIPlaysAll_PiAgentUpdate_H

#include <QString>

class QVBoxLayout;
class QWidget;

namespace PokemonAutomation{
namespace AIPlaysAll{


//  Where the agent is: what the setup of the phone saved.
struct PiAgentAddress{
    QString host;
    int port = 0;
    QString token;
};
PiAgentAddress saved_pi_agent();

//  Adds the part to "layout" (in "parent"), and asks the Pi at once which agent it runs (in a
//  thread of its own: the window does not wait). Nothing when "address" has no host.
void add_pi_agent_update(QWidget& parent, QVBoxLayout* layout, const PiAgentAddress& address);



}
}
#endif
