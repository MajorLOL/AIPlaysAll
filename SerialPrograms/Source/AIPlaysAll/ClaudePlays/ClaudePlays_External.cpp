/*  AIPlaysAll AI Plays: Another AI program plays
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <chrono>
#include <string>
#include <utility>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Globals.h"
#include "AIPlaysAll/Assistant/Assistant_Mcp.h"
#include "ClaudePlays_External.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


WhoPlays::WhoPlays()
    : PLAYER(
        "<b>Who plays:</b><br>\"The program's AI\": the AI of the panel \"AI Assistant\" plays; with your Claude API "
        "key each request is billed to you. \"Another AI program\": you run Claude Code, Codex or another AI "
        "program yourself (on your own subscription, say), and it calls the game's tools through a "
        "server of this program on this computer. The program then needs no key and pays nothing, and the "
        "goal is the one you give that AI program, not the one below. The file AIPlaysAll-Mcp-Connect.txt in the "
        "settings folder says how to connect it, once.",
        {
            {Player::API,           "api",          "The program's AI"},
            {Player::CLAUDE_CODE,   "claude-code",  "Another AI program (such as Claude Code or Codex)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Player::API
    )
    , PORT(
        "<b>Port of the server (\"Another AI program\"):</b><br>The program listens on this computer only "
        "(127.0.0.1). Keep it the same and your AI program stays connected from one start to the next.",
        LockMode::LOCK_WHILE_RUNNING,
        28417, 1024, 65535
    )
    , IDLE(
        "<b>Stop after minutes without a call (\"Another AI program\"):</b><br>Counted from the start for the "
        "first call. 0: waits for ever (until that program calls done, the limit on actions is reached, or you "
        "stop the program).",
        LockMode::LOCK_WHILE_RUNNING,
        30, 0, 1440
    )
{}


Ending serve_claude_code(
    Logger& logger, Host& host, Game& game,
    const WhoPlays& who, const Limits& limits
){
    const std::string settings_folder = SETTINGS_PATH();
    const uint32_t wanted_port = who.PORT;
    const uint32_t idle_minutes = who.IDLE;

    std::string error;
    McpSession::Setup setup;
    setup.version = PROGRAM_BUILD;
    setup.instructions = game.instructions();
    setup.tools = external_tools(game);
    setup.token = Assistant::mcp_token(settings_folder, false, error);
    if (setup.token.empty()){
        throw UserSetupError(logger, "The server cannot start: it has no token (" + error + ").");
    }
    if (!error.empty()){
        host.log("AI Plays: " + error + " The token holds until the program closes.", COLOR_ORANGE);
    }
    setup.port = (int)wanted_port;
    const std::string token = setup.token;

    McpSession mcp(std::move(setup));
    const std::string start_error = mcp.start(host.scope());
    if (!start_error.empty()){
        throw UserSetupError(
            logger,
            "The server cannot listen on port " + std::to_string(wanted_port) + ": " + start_error +
            " Another program may use that port: pick another under \"Port of the server\"."
        );
    }

    std::string file_error;
    const std::string file = Assistant::write_mcp_connect_file(settings_folder, mcp.port(), token, file_error);
    const std::chrono::seconds idle(60 * (int64_t)idle_minutes);
    host.log(
        "AI Plays: listening on 127.0.0.1:" + std::to_string(mcp.port()) + " for another AI program, at most " +
        std::to_string(limits.max_actions) + " actions" +
        (idle_minutes > 0 ? ", until " + std::to_string(idle_minutes) + " minutes pass without a call" : std::string()) +
        ". " + (file.empty()
            ? "The file that says how to connect an AI program could not be written (" + file_error + ")."
            : "How to connect an AI program such as Claude Code or Codex (once): see " + file + ". It holds the token, so it is not in this log."),
        file.empty() ? COLOR_ORANGE : COLOR_BLUE
    );
    host.show("Waiting for the other AI program", COLOR_GREEN);

    return serve_external(host, game, mcp, limits, idle);
}



}
}
}
