/*  AIPlaysAll: Pokemon Automation's MCP server, on and off in the settings
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Pokemon Automation's MCP server (Integrations/McpServer, their PR #2032)
 *  lets an AI agent on this computer (Claude Code, Codex, ...) see the
 *  consoles of the open page and press their buttons while no program runs.
 *  Pokemon Automation turns it on with "--mcp" or a checkbox in their sidebar,
 *  which AIPlaysAll's window does not have: here it is the option "MCP server
 *  for AI agents" in the settings, and "--mcp" still works.
 *
 *  Not AIPlaysAll's own MCP server (Assistant/Assistant_McpServer.h), which
 *  belongs to the program AI Plays while it runs, with a token and the limits
 *  of that program. The two do not get in each other's way: this one refuses
 *  buttons while a program runs.
 *
 *  Off (the default) it is not listening and takes no thread and no memory.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PaMcpServer_H
#define PokemonAutomation_AIPlaysAll_PaMcpServer_H

#include <cstdint>
#include <optional>
#include <string>

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace AIPlaysAll{

struct ProgramRun;
struct RunResets;
struct StoryProgress;
namespace PartCounts{
    struct RunParts;
}


//  The port of this installation when the option is left at Pokemon
//  Automation's 20545: installation 2 gets 20546, 3 gets 20547, and so on, so
//  that each installation can have the server at once.
uint16_t pa_mcp_port_of_installation(uint16_t setting, const std::string& installation);

//  At the start, before the main window: makes the server and starts it when
//  the option is on or the command line said "--mcp" ("command_line_port":
//  the port of "--mcp-port", which then wins over the option).
void start_pa_mcp_server(bool command_line_on, std::optional<uint16_t> command_line_port);

//  Before the main window and its pages go away: no agent reaches a console
//  that is closing. Safe to call twice.
void stop_pa_mcp_server();

//  What its get_status adds about the program that runs, or the last one: the
//  part of the story, the badges and the last save (the AutoStories), the
//  resets back to that save, and the parts that failed. Empty when there is
//  nothing to say, else "\nThis run of ...:\n- ...\n". "now" in ms since 1970.
std::string pa_mcp_run_text(
    const ProgramRun& run, const StoryProgress& story,
    const RunResets& resets, const PartCounts::RunParts& parts, int64_t now
);
//  Of this process, now, without what is private (AIPlaysAll_Scrub.h).
std::string pa_mcp_run_text();

void add_tests_PaMcpServer(UnitTestDatabase& database);


}
}
#endif
