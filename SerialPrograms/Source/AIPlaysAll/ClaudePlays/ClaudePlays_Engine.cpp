/*  AIPlaysAll AI Plays: the session
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <deque>
#include <utility>
#include <QByteArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include "Common/Cpp/CancellableScope.h"
#include "AIPlaysAll/Assistant/Assistant_Models.h"
#include "ClaudePlays_Engine.h"
#include "ClaudePlays_Takeover.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{



std::string trimmed(const std::string& text){
    size_t first = 0;
    size_t last = text.size();
    while (first < last && std::isspace((unsigned char)text[first])){
        first++;
    }
    while (last > first && std::isspace((unsigned char)text[last - 1])){
        last--;
    }
    return text.substr(first, last - first);
}

std::string one_line(const std::string& text, size_t limit){
    std::string line;
    bool space = false;
    for (char ch : trimmed(text)){
        if (std::isspace((unsigned char)ch)){
            space = true;
            continue;
        }
        if (space && !line.empty()){
            line += ' ';
        }
        space = false;
        line += ch;
    }
    if (line.size() > limit){
        //  Not in the middle of a character of more than one byte.
        size_t cut = limit;
        while (cut > 0 && ((unsigned char)line[cut] & 0xc0) == 0x80){
            cut--;
        }
        line.resize(cut);
        line += "...";
    }
    return line;
}

std::string money(double usd){
    const long long cents = (long long)(usd * 100.0 + 0.5);
    const std::string rest = std::to_string(cents % 100);
    return "$" + std::to_string(cents / 100) + "." + (rest.size() < 2 ? "0" + rest : rest);
}

std::string usage_line(const PlayUsage& usage){
    std::string line = std::to_string(usage.tokens) + " tokens in " + std::to_string(usage.requests) +
        (usage.requests == 1 ? " request" : " requests") + ", " + std::to_string(usage.sent_bytes / 1000) + " kB sent";
    if (usage.cost_known && usage.requests > 0){
        line += usage.cost_usd < 0.005 ? ", less than $0.01" : ", about " + money(usage.cost_usd);
    }
    return line;
}

void Timing::thought(double seconds){
    thinking_seconds += seconds;
    slowest_thinking = std::max(slowest_thinking, seconds);
    turns++;
}
void Timing::acted(double seconds){
    acting_seconds += seconds;
    actions++;
}

std::string seconds_line(double seconds){
    char text[32];
    std::snprintf(text, sizeof(text), "%.1f s", seconds);
    return text;
}

const std::string AI_SAYS = "AI: ";

std::string timing_line(const Timing& timing, const std::string& who){
    if (timing.turns == 0 && timing.actions == 0){
        return "";
    }
    std::string line = "Reaction time:";
    if (timing.turns > 0){
        line += " " + who + " " + seconds_line(timing.thinking_seconds / (double)timing.turns) + " a turn (slowest " +
            seconds_line(timing.slowest_thinking) + ")";
    }
    if (timing.actions > 0){
        line += std::string(timing.turns > 0 ? "," : "") + " the console " +
            seconds_line(timing.acting_seconds / (double)timing.actions) + " an action";
    }
    return line + ".";
}


const char* model_id(Model model){
    switch (model){
    case Model::HAIKU:      return Assistant::Models::HAIKU;
    case Model::SONNET:     return Assistant::Models::SONNET;
    case Model::OPUS:       return Assistant::Models::OPUS;
    case Model::FABLE:      return Assistant::Models::FABLE;
    }
    return Assistant::Models::PLAY_DEFAULT;
}



std::vector<PlayTool> session_tools(){
    std::vector<PlayTool> tools;
    tools.push_back(PlayTool{
        "note",
        "Writes a line down for yourself. The program starts the conversation over now and then to save "
        "tokens, and only your notes and the last few actions come along: note where the player is, what is "
        "done and what comes next whenever that changes.",
        R"({"type":"object","properties":{"text":{"type":"string"}},"required":["text"]})"
    });
    tools.push_back(PlayTool{
        "done",
        "Ends the session: the goal is reached, or it cannot be reached. Say which, and what was done.",
        std::string(R"({"type":"object","properties":{"reached":{"type":"boolean"},)") +
        R"("summary":{"type":"string"}},"required":["reached","summary"]})"
    });
    return tools;
}

std::vector<PlayTool> external_tools(const Game& game){
    std::vector<PlayTool> tools = game.tools();
    for (PlayTool& tool : session_tools()){
        //  The client keeps its own notes.
        if (tool.name != "note"){
            tools.push_back(std::move(tool));
        }
    }
    return tools;
}

PlaySession::Setup make_setup(const Game& game, Model model){
    PlaySession::Setup setup;
    setup.model = model_id(model);
    setup.effort = "low";
    setup.system = game.instructions();
    setup.tools = game.tools();
    for (PlayTool& tool : session_tools()){
        setup.tools.push_back(std::move(tool));
    }
    setup.max_tokens = 4000;
    return setup;
}



namespace{

//  The last actions that go along into a conversation that starts over.
const size_t JOURNAL_LINES = 6;
//  How much of Claude's notes is kept (the newest).
const size_t NOTES_CHARACTERS = 2500;
//  Claude ending its turn without a tool call this often in a row ends the
//  session.
const int MAX_NUDGES = 3;

//  How long a call of Claude Code waits for the player to give the
//  controller back before it is refused (its client may give up on a call
//  that takes longer). A session through the API waits as long as it takes:
//  that costs nothing.
const double EXTERNAL_WAIT_SECONDS = 20;

//  Waits until the player gives the controller back: by the program's
//  button, or by itself (auto return). False when "max_seconds" (< 0: no
//  limit) went by first.
bool wait_for_controller(Host& host, Takeover& takeover, double max_seconds){
    using Clock = std::chrono::steady_clock;
    const Clock::time_point start = Clock::now();
    bool told = false;
    while (takeover.user_has_control()){
        if (takeover.check_auto_return()){
            host.log("AI Plays: no key for a while: the controller goes back to the AI.", COLOR_BLUE);
            break;
        }
        if (max_seconds >= 0 && std::chrono::duration<double>(Clock::now() - start).count() >= max_seconds){
            return false;
        }
        if (!told){
            told = true;
            host.show("You have the controller. The AI waits until you give it back.", COLOR_ORANGE);
        }
        host.scope().wait_for(std::chrono::milliseconds(100));
    }
    host.show("The AI has the controller again.", COLOR_GREEN);
    return true;
}

//  Runs a call of Claude's on the console, unless the player has taken the
//  controller (ClaudePlays_Takeover.h): then it waits for it to be given
//  back, at most "max_wait_seconds" (< 0: no limit), and tells Claude.
//  "ran": the call was run (it counts as an action).
PlayResult run_call(Host& host, Game& game, const PlayCall& call, double max_wait_seconds, bool& ran){
    Takeover* takeover = host.takeover();
    ran = false;
    if (takeover != nullptr && takeover->user_has_control()){
        const std::string refused = takeover->refused_text();
        PlayResult result;
        result.is_error = true;
        if (!wait_for_controller(host, *takeover, max_wait_seconds)){
            result.text = refused + " Call again in a while: each call waits up to " +
                std::to_string((int)EXTERNAL_WAIT_SECONDS) + " s for it.";
            return result;
        }
        result.text =
            "Not done: the player took the controller, played by hand and has given it back now. The screen may "
            "have changed: look before you go on.";
        return result;
    }

    const uint64_t takeovers = takeover == nullptr ? 0 : takeover->takeovers();
    PlayResult result = game.run(call);
    ran = true;
    if (takeover != nullptr && takeover->takeovers() != takeovers){
        //  The player took over while it ran: the console stopped it.
        if (wait_for_controller(host, *takeover, max_wait_seconds)){
            result.text += " The player played by hand and has given the controller back now: look before you go "
                "on.";
        }else{
            result.text += " The player still has the controller: your calls are not done until it is given back. "
                "Call again in a while.";
        }
    }
    return result;
}

//  What a session keeps while it runs: Claude's notes (one a line) and the
//  last actions with what came of them. A conversation that starts over
//  begins with them.
struct Kept{
    std::string notes;
    std::deque<std::string> journal;
    uint64_t actions = 0;
};

//  A few words on a call, for the log and the journal.
std::string call_words(const PlayCall& call){
    return call.name + " " + one_line(call.input, 120);
}

QJsonObject input_of(const PlayCall& call){
    return QJsonDocument::fromJson(QByteArray(call.input.data(), (qsizetype)call.input.size())).object();
}

//  What a conversation begins with.
std::string first_message(const Kept& kept, const std::string& goal, const std::string& screen){
    std::string text = "Goal: " + goal + "\n\n";
    if (kept.actions > 0){
        text += "The program started this conversation over to save tokens, after " +
            std::to_string(kept.actions) + " actions.\n";
        text += kept.notes.empty()
            ? "You wrote no notes down.\n"
            : "Your notes:\n" + kept.notes;
        if (!kept.journal.empty()){
            text += "The last actions before that, with what came of them:\n";
            for (const std::string& line : kept.journal){
                text += "- " + line + "\n";
            }
        }
        text += "\n";
    }
    text += "Screen now: " + screen;
    return text;
}

}   //  namespace



Ending play(
    Host& host, Game& game, PlaySession& claude,
    const std::string& goal, const Limits& limits
){
    Kept kept;
    Ending ending;

    bool warned_no_price = false;
    auto counted = [&](){
        const PlayUsage usage = claude.usage();
        host.count(kept.actions, usage);
        if (!usage.cost_known && limits.max_cost > 0 && !warned_no_price){
            warned_no_price = true;
            host.log(
                "AI Plays: the price of the model is not known, so the cost limit cannot stop the session. The "
                "limit on actions still does. (Under \"AI services\", in the settings of the AI Assistant: fill in its price, "
                "or choose a model from the list of OpenRouter.)",
                COLOR_ORANGE
            );
        }
        return usage;
    };

    //  The bytes of the pictures in the conversation that goes on.
    uint64_t picture_bytes = 0;
    claude.start(first_message(kept, goal, game.screen()));

    std::string summary;
    int nudges = 0;
    //  Everything Claude did, the notes and the turns without a tool call
    //  included: they cost requests like an action does.
    uint64_t turns = 0;
    using Clock = std::chrono::steady_clock;
    const auto since = [](Clock::time_point start){
        return std::chrono::duration<double>(Clock::now() - start).count();
    };
    double thinking = 0;
    while (summary.empty()){
        //  The request went out just before (start, say or finish).
        const Clock::time_point asked = Clock::now();
        const PlayEvent event = claude.wait(host.scope());
        thinking = since(asked);
        ending.timing.thought(thinking);
        const PlayUsage usage = counted();
        if (!event.said.empty()){
            host.log(AI_SAYS + one_line(event.said, 600), COLOR_PURPLE);
            host.show(AI_SAYS + event.said, COLOR_WHITE);
        }
        turns++;
        if (limits.max_cost > 0 && usage.cost_usd >= limits.max_cost){
            summary = "Stopped at a cost of about " + money(usage.cost_usd) + ", the most this session may cost.";
            break;
        }
        if (turns > 2 * limits.max_actions + 20){
            summary = "Stopped: the AI took far more turns than the actions this session may take.";
            break;
        }

        if (event.kind == PlayEvent::Kind::FAILED){
            ending.failed = true;
            summary = "The AI could not be reached, after " + std::to_string(kept.actions) + " actions (" +
                usage_line(usage) + "): " + event.message;
            break;
        }
        if (event.kind == PlayEvent::Kind::REFUSED){
            summary = "The AI declined to go on. " + event.message;
            break;
        }
        if (event.kind == PlayEvent::Kind::ANSWERED || event.kind == PlayEvent::Kind::CUT_OFF){
            //  A turn without a tool call: it has to call done to end.
            if (++nudges >= MAX_NUDGES){
                summary = "The AI stopped calling tools without saying that it is done.";
                break;
            }
            claude.say(
                "The program: go on with the goal through the tools. If it is reached, or cannot be reached, "
                "call done."
            );
            continue;
        }

        //  A call.
        nudges = 0;
        const PlayCall& call = event.call;
        if (call.name == "done"){
            const QJsonObject input = input_of(call);
            const bool reached = input.value("reached").toBool(false);
            //  The host may want Claude to go on (a detour of the chat that
            //  gives up with most of its time left).
            std::string go_on = host.before_done(reached, kept.actions);
            if (!go_on.empty()){
                host.log("AI Plays: done is not taken yet: " + one_line(go_on, 300), COLOR_ORANGE);
                PlayResult result;
                result.is_error = true;
                result.text = std::move(go_on);
                claude.finish(call, std::move(result));
                continue;
            }
            ending.reached = reached;
            summary = std::string(ending.reached ? "The AI says the goal is reached. " : "The AI says the goal is not reached. ") +
                one_line(input.value("summary").toString().toStdString(), 600);
            break;
        }
        if (call.name == "note"){
            const std::string note = one_line(input_of(call).value("text").toString().toStdString(), 400);
            PlayResult result;
            if (note.empty()){
                result.is_error = true;
                result.text = "\"text\" was empty: nothing was written down.";
            }else{
                kept.notes += "- " + note + "\n";
                //  The newest notes are the ones to keep.
                while (kept.notes.size() > NOTES_CHARACTERS){
                    const size_t line_end = kept.notes.find('\n');
                    kept.notes.erase(0, line_end == std::string::npos ? kept.notes.size() : line_end + 1);
                }
                host.log("The AI's note: " + note, COLOR_PURPLE);
                result.text = "Written down.";
            }
            claude.finish(call, std::move(result));
            continue;
        }

        host.log("AI Plays: " + call_words(call));
        host.show(call_words(call), COLOR_CYAN);
        const Clock::time_point started = Clock::now();
        bool ran = false;
        const PlayResult result = run_call(host, game, call, -1, ran);
        const double acting = since(started);
        if (ran){
            ending.timing.acted(acting);
            kept.actions++;
        }
        counted();
        host.log(
            std::string("AI Plays:   ") + (result.is_error ? "(not done) " : "") + one_line(result.text, 500) +
            (result.image.empty() ? "" : " [with a picture]") +
            " (the AI " + seconds_line(thinking) + ", the console " + seconds_line(acting) + ")",
            result.is_error ? COLOR_ORANGE : Color()
        );

        //  The conversation has grown: it starts over, and what came of this
        //  call goes along in the journal instead of back into the long
        //  conversation. A picture cannot go along that way, so with one the
        //  conversation goes on a little longer.
        picture_bytes += result.image.size();
        const bool grown =
            usage.conversation_tokens >= limits.restart_at_tokens ||
            picture_bytes >= limits.restart_at_picture_bytes;
        const bool far_grown =
            usage.conversation_tokens >= limits.restart_at_tokens / 4 * 5 ||
            picture_bytes >= limits.restart_at_picture_bytes / 4 * 5;
        const bool starts_over = grown && (result.image.empty() || far_grown);

        kept.journal.push_back(
            call_words(call) + " -> " + one_line(result.text, 240) +
            (starts_over && !result.image.empty() ? " (Its picture did not come along: look again.)" : "")
        );
        while (kept.journal.size() > JOURNAL_LINES){
            kept.journal.pop_front();
        }

        if (kept.actions >= limits.max_actions){
            summary = "Stopped after " + std::to_string(kept.actions) + " actions, the most this session may take.";
            break;
        }
        if (ran && kept.actions % 10 == 0){
            host.log(
                "AI Plays: " + std::to_string(kept.actions) + " actions so far, " + usage_line(usage) + ". " +
                timing_line(ending.timing, "the AI"),
                COLOR_BLUE
            );
        }

        if (starts_over){
            host.log(
                "AI Plays: the conversation has grown to " + std::to_string(usage.conversation_tokens) +
                " tokens and " + std::to_string(picture_bytes / 1000) + " kB of pictures. Starting it over "
                "with the AI's notes and the last actions.",
                COLOR_BLUE
            );
            picture_bytes = 0;
            claude.start(first_message(kept, goal, game.screen()));
            continue;
        }
        claude.finish(call, result);
    }

    ending.usage = counted();
    ending.actions = kept.actions;
    if (!ending.failed){
        summary += " " + std::to_string(kept.actions) + (kept.actions == 1 ? " action, " : " actions, ") +
            usage_line(ending.usage) + ".";
        const std::string timed = timing_line(ending.timing, "the AI");
        if (!timed.empty()){
            summary += " " + timed;
        }
    }
    ending.summary = summary;
    return ending;
}


Ending serve_external(
    Host& host, Game& game, McpSession& mcp,
    const Limits& limits, std::chrono::seconds idle
){
    using Clock = std::chrono::steady_clock;
    Ending ending;
    uint64_t actions = 0;
    uint64_t clients_seen = 0;
    Clock::time_point last = Clock::now();
    bool called = false;
    //  When the result of the last call went out: Claude Code's turn is from
    //  then until the next call.
    Clock::time_point answered;
    bool waiting_for_turn = false;

    std::string summary;
    while (summary.empty()){
        const uint64_t clients = mcp.clients();
        if (clients != clients_seen){
            clients_seen = clients;
            host.log("AI Plays: a client connected (" + std::to_string(clients) + " so far).", COLOR_BLUE);
            //  Somebody is there: the wait for the first call starts over.
            last = Clock::now();
        }
        PlayCall call;
        if (!mcp.wait(host.scope(), std::chrono::milliseconds(250), call)){
            if (idle.count() > 0 && Clock::now() - last >= idle){
                const int64_t minutes = (idle.count() + 59) / 60;
                summary = std::string(called ? "No call came for " : "No call came in ") + std::to_string(minutes) +
                    (minutes == 1 ? " minute" : " minutes") + ": the program stopped listening.";
            }
            continue;
        }
        last = Clock::now();
        called = true;
        double thinking = -1;
        if (waiting_for_turn){
            thinking = std::chrono::duration<double>(last - answered).count();
            ending.timing.thought(thinking);
        }

        if (call.name == "done"){
            const QJsonObject input = input_of(call);
            const bool reached = input.value("reached").toBool(false);
            std::string go_on = host.before_done(reached, actions);
            if (!go_on.empty()){
                host.log("AI Plays: done is not taken yet: " + one_line(go_on, 300), COLOR_ORANGE);
                PlayResult result;
                result.is_error = true;
                result.text = std::move(go_on);
                mcp.finish(call, std::move(result));
                waiting_for_turn = true;
                answered = Clock::now();
                continue;
            }
            ending.reached = reached;
            summary = std::string(ending.reached ? "The AI says the goal is reached. " : "The AI says the goal is not reached. ") +
                one_line(input.value("summary").toString().toStdString(), 600);
            PlayResult result;
            result.text = "The session is over: the program stops listening. Start it again for another goal.";
            mcp.finish(call, std::move(result));
            break;
        }

        host.log("AI Plays: " + call_words(call));
        host.show(call_words(call), COLOR_CYAN);
        const Clock::time_point started = Clock::now();
        bool ran = false;
        PlayResult result = run_call(host, game, call, EXTERNAL_WAIT_SECONDS, ran);
        const double acting = std::chrono::duration<double>(Clock::now() - started).count();
        if (ran){
            ending.timing.acted(acting);
            actions++;
        }
        host.count(actions, PlayUsage());
        host.log(
            std::string("AI Plays:   ") + (result.is_error ? "(not done) " : "") + one_line(result.text, 500) +
            (result.image.empty() ? "" : " [with a picture]") +
            (thinking >= 0 ? " (the AI program " + seconds_line(thinking) + ", the console " : " (the console ") +
            seconds_line(acting) + ")",
            result.is_error ? COLOR_ORANGE : Color()
        );
        if (ran && actions % 10 == 0){
            host.log(
                "AI Plays: " + std::to_string(actions) + " actions so far. " + timing_line(ending.timing, "the AI program"),
                COLOR_BLUE
            );
        }

        if (actions >= limits.max_actions){
            summary = "Stopped after " + std::to_string(actions) + " actions, the most this session may take.";
            //  The client is told, so that it does not call into nothing.
            result.text += "\nThe program stops here: the most actions for this session (" +
                std::to_string(limits.max_actions) + ") is reached. Nothing more will be done.";
        }
        mcp.finish(call, std::move(result));
        answered = Clock::now();
        waiting_for_turn = true;
    }

    ending.actions = actions;
    summary += " " + std::to_string(actions) + (actions == 1 ? " action." : " actions.");
    const std::string timed = timing_line(ending.timing, "the AI program");
    if (!timed.empty()){
        summary += " " + timed;
    }
    ending.summary = summary;
    return ending;
}



}
}
}
