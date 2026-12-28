/*  AIPlaysAll Pokemon Showdown: the client
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Goes to a Pokemon Showdown server under a name, gets into battles (somebody
 *  challenges it, it challenges somebody, or the ladder), and plays them one at a time:
 *  what the server says of a battle goes to a BattlePlayer (Showdown_Player.h), and what
 *  that chooses goes back.
 *
 *  What it never does: play on the official site with an account that is not registered
 *  there as a bot, join a tournament, or answer in the chat.
 *
 *  No Qt in this header.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Showdown_Client_H
#define PokemonAutomation_AIPlaysAll_Showdown_Client_H

#include <stddef.h>
#include <stdint.h>
#include <memory>
#include <string>
#include <vector>
#include "Common/Cpp/Color.h"
#include "Showdown_Player.h"
#include "Showdown_WebSocket.h"

namespace PokemonAutomation{
    class CancellableScope;
namespace AIPlaysAll{
namespace Showdown{


constexpr const char* OFFICIAL_SITE = "https://play.pokemonshowdown.com";
constexpr const char* BOT_POLICY = "https://www.smogon.com/forums/threads/initial-policy-on-bots.3789528/";


//  "[Gen 9] Random Battle" -> "gen9randombattle", "Ash K." -> "ashk": how the server
//  compares names.
std::string to_id(const std::string& text);

//  "localhost:8000", "http://192.168.1.5:8000/", "wss://example.org/showdown/websocket"
struct ServerAddress{
    WebSocketAddress socket;
    //  Where a browser sees it: "http://localhost:8000".
    std::string page;
    //  What is wrong with the text, for the user. Empty: nothing.
    std::string error;
};
ServerAddress parse_address(const std::string& text);
ServerAddress official_address();
//  The servers of the official site, whatever the user calls them.
bool is_official(const std::string& host);


enum class Job{
    WAIT,       //  Until somebody challenges it.
    CHALLENGE,  //  Challenges one person.
    LADDER,
};

struct ClientSettings{
    ServerAddress server;
    //  Where a registered name logs in.
    std::string login_url = std::string(OFFICIAL_SITE) + "/api/login";
    //  Also on a server that is not the official site (for the tests).
    bool always_log_in = false;
    std::string name;
    std::string password;
    //  The user says that this account is registered as a bot on the official site.
    bool registered_bot = false;

    Job job = Job::WAIT;
    //  For CHALLENGE.
    std::string foe;
    //  For WAIT: only these may challenge it. Empty: everyone.
    std::vector<std::string> allowed;
    //  "gen9randombattle". Empty (only for WAIT): every one that it can play.
    std::string format;
    //  Packed (Showdown_Team.h). Empty: none.
    std::string team;
    //  0: until it is stopped.
    size_t battles = 0;
    bool timer = false;
    //  One line in the chat when a battle starts. Empty: nothing.
    std::string greeting;
    PlayerSettings player;

    //  Between two messages to the server, which holds up who sends them faster.
    int message_gap_ms = 700;
    //  The first wait after a lost connection; the next ones are longer.
    int reconnect_ms = 5000;
    //  With the other player away and no timer: it is started after this time.
    int idle_ms = 5 * 60 * 1000;
};

//  Why these settings cannot be used, for the user. Empty: they can.
std::string why_not_settings(const ClientSettings& settings);

//  Why this challenge is declined, for the log. Empty: it is not.
std::string why_decline(
    const ClientSettings& settings,
    const std::string& from, const std::string& format, bool random_team
);


//  What the client tells while it plays. In the thread of run().
class ClientHost{
public:
    virtual ~ClientHost() = default;

    virtual void log(const std::string& text, Color color = Color()) = 0;
    //  Which of the options is played: the index. (The first is the best.)
    virtual size_t pick(const BattlePlayer& player, const Decision& decision);
    //  "link": the battle in a browser.
    virtual void battle_started(const std::string& foe, const std::string& link);
    virtual void battle_ended(const BattleResult& result);
    //  A battle that ended without a result: the server forgot it.
    virtual void battle_lost_sight_of();
};


class Client{
public:
    Client(CancellableScope& scope, ClientHost& host, ClientSettings settings);
    ~Client();
    Client(const Client&) = delete;
    void operator=(const Client&) = delete;

    //  Until the battles are played. Throws OperationFailedException when it cannot go on (the
    //  name, the team, the connection), and OperationCancelledException when the scope
    //  is cancelled: a battle that is still going on is given up then.
    void run();

    size_t battles() const;

private:
    struct Data;
    std::unique_ptr<Data> m_data;
};


}
}
}
#endif
