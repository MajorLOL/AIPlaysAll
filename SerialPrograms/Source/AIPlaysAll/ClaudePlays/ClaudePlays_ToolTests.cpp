/*  AIPlaysAll AI Plays: a made-up console for the tests of a game's tools
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <memory>
#include "ClaudePlays_Expert.h"
#include "ClaudePlays_ToolTests.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


PlayResult call_tool(PlayConsole& console, GameId game, const std::string& name, const std::string& input){
    AnyGame any(console, GameFacts(), AnyGameOptions(), make_screen_expert(game));
    PlayCall call;
    call.name = name;
    call.input = input;
    return any.run(call);
}


std::string tool_cases_failure(GameId game, const std::vector<ToolCase>& cases){
    const std::unique_ptr<GameExpert> expert = make_screen_expert(game);
    if (!expert){
        return "no tools";
    }
    if (expert->instructions().empty() || expert->instructions().size() > 6000){
        return "instructions of " + std::to_string(expert->instructions().size()) + " characters";
    }
    for (const PlayTool& tool : expert->tools()){
        if (std::none_of(cases.begin(), cases.end(), [&](const ToolCase& item){ return item.runs && tool.name == item.tool; })){
            return "nothing runs " + tool.name;
        }
        if (expert->instructions().find(tool.name) == std::string::npos){
            return "the instructions do not name " + tool.name;
        }
    }
    for (const ToolCase& item : cases){
        const std::string what = std::string(item.tool) + " " + item.input;
        TextConsole console(game);
        console.can_run = true;
        const PlayResult result = call_tool(console, game, item.tool, item.input);
        if (item.runs != (console.routines.size() == 1) || item.runs == result.is_error){
            return what + ": " + result.text;
        }
        if (!item.runs && result.text.find("Nothing was done.") == std::string::npos){
            return what + " does not say that nothing was done: " + result.text;
        }
        if (item.runs && (console.routines[0] < std::chrono::minutes(1) || console.routines[0] > std::chrono::minutes(20))){
            return what + ": the time it gets";
        }
        //  A console that cannot run them says so.
        TextConsole other(game);
        const PlayResult none = call_tool(other, game, item.tool, item.input);
        if (!none.is_error || none.text.find("Nothing was done.") == std::string::npos){
            return what + " on another console: " + none.text;
        }
    }
    return "";
}


}
}
}
