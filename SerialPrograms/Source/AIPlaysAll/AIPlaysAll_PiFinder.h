/*  AIPlaysAll Pi finder: the Raspberry Pi of the phone, found on the network when its name is not
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  "Test the connection" on the page "Connect the Raspberry Pi" asks the agent by the address that
 *  was typed (aiplaysall.local by default). When that name is not found, or nothing answers there,
 *  this looks on the computer's own network for it: every address of the local /24 (or the smaller
 *  network the computer is on), the Raspberry Pis of the ARP table first, asked on the agent's port
 *  for GET /v1/ping. Only an answer of the AIPlaysAll agent counts: another Raspberry Pi on the same
 *  network, or something else that has the port open, is never proposed.
 *
 *  Only private IPv4 networks of this computer's own network cards are looked at, never anything
 *  beyond them, and it takes a few seconds at most (call it from a thread of its own).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PiFinder_H
#define PokemonAutomation_AIPlaysAll_PiFinder_H

#include <cstdint>
#include <utility>
#include <vector>
#include <QByteArray>
#include <QString>
#include <QStringList>

namespace PokemonAutomation{
namespace AIPlaysAll{


//  The name the SD card gives the Pi (PiCard: hostname "aiplaysall").
extern const char* const PI_DEFAULT_NAME;   //  "aiplaysall.local"

struct FoundAgent{
    QString address;    //  "192.168.0.189"
    QString version;    //  of the agent, as /v1/ping says it
};

//  The agents that answered, in the order the addresses were asked (the Raspberry Pis of the ARP
//  table first). "first_only": stops at the first one. "deadline_msec": no new address is asked
//  after it.
std::vector<FoundAgent> probe_agents(const QStringList& addresses, int port, int deadline_msec, bool first_only);

//  The agents on this computer's own networks (see above). "searched" (when not null) gets the
//  networks that were looked at, like "192.168.0.0/24", for the message.
std::vector<FoundAgent> find_pi_agents(int port, int deadline_msec, QStringList* searched = nullptr);


//  The parts, apart so that they can be tested.

//  A MAC address of the Raspberry Pi Foundation / Raspberry Pi Ltd ("e4-5f-01-..", "B8:27:EB:..").
bool is_pi_mac(const QString& mac);
//  The lines of `arp -a` (Windows) or of /proc/net/arp (Linux): pairs of an IPv4 address and its MAC,
//  the MAC as "aa:bb:cc:dd:ee:ff".
std::vector<std::pair<QString, QString>> parse_arp_table(const QString& text);
//  The answer of an HTTP server to GET /v1/ping: true only when it is the AIPlaysAll agent.
bool is_agent_answer(const QByteArray& answer, QString* version = nullptr);
//  10.0.0.0/8, 172.16.0.0/12, 192.168.0.0/16.
bool is_private_ipv4(uint32_t address);
//  The addresses to ask around "own": its network when that is a /24 or smaller, otherwise the /24
//  it is in. Without "own", the network address and the broadcast address.
std::vector<uint32_t> neighbour_addresses(uint32_t own, int prefix_length);
//  "aiplaysall.local" when "typed" looks like a typo of it ("aiplayall.local", "aiplaysall.locl"),
//  otherwise empty (also when it is that name, in any case).
QString meant_pi_name(const QString& typed);

int run_pi_finder_checks(QStringList& report);


}
}
#endif
