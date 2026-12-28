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
#include <vector>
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
        "tokens, and only your notes and the last few actions come along (and what was tried in vain on the "
        "screen as it is then): note where the player is, what is done and what comes next whenever that "
        "changes. A note holds " +
        std::to_string(Notes::NOTE_CHARACTERS) + " characters, all of them together " +
        std::to_string(Notes::ALL_CHARACTERS) + ". Give what changes an \"about\": the new note then takes "
        "the place of the old one about the same.",
        std::string(R"({"type":"object","properties":{"text":{"type":"string"},)") +
        R"("about":{"type":"string","description":"One or two words, such as place, team or next. )" +
        R"(With an empty text the note about it goes."}},"required":["text"]})"
    });
    tools.push_back(PlayTool{
        "done",
        "Ends the session: the goal is reached, or it cannot be reached. Say which, and what was done.",
        std::string(R"({"type":"object","properties":{"reached":{"type":"boolean"},)") +
        R"("summary":{"type":"string"}},"required":["reached","summary"]})"
    });
    return tools;
}

std::string Notes::Note::line() const{
    return "- " + (about.empty() ? std::string() : about + ": ") + text + "\n";
}
std::string Notes::lines() const{
    std::string all;
    for (const Note& note : m_notes){
        all += note.line();
    }
    return all;
}
PlayResult Notes::write(const std::string& given_text, const std::string& given_about){
    PlayResult result;
    std::string about = one_line(given_about, 40);
    for (char& ch : about){
        ch = (char)std::tolower((unsigned char)ch);
    }
    const std::string text = one_line(given_text, NOTE_CHARACTERS);
    //  Without the limit, to tell whether it cut anything off.
    const size_t whole = one_line(given_text, given_text.size()).size();

    //  The one about the same goes, whatever comes in its place.
    bool replaced = false;
    if (!about.empty()){
        for (size_t index = 0; index < m_notes.size(); index++){
            if (m_notes[index].about == about){
                m_notes.erase(m_notes.begin() + (ptrdiff_t)index);
                replaced = true;
                break;
            }
        }
    }
    if (text.empty()){
        if (replaced){
            result.text = "The note about \"" + about + "\" is gone.";
        }else{
            result.is_error = true;
            result.text = about.empty()
                ? std::string("\"text\" was empty: nothing was written down.")
                : "\"text\" was empty, and there is no note about \"" + about + "\": nothing was done.";
        }
        return result;
    }
    m_notes.push_back(Note{about, text});
    result.text = "Written down.";
    if (replaced){
        result.text += " It took the place of the note about \"" + about + "\".";
    }
    if (whole > NOTE_CHARACTERS){
        const std::string kept = text.substr(0, text.size() - 3);
        const size_t from = kept.size() > 40 ? kept.size() - 40 : 0;
        const size_t space = kept.find(' ', from);
        result.text +=
            " But a note holds " + std::to_string(NOTE_CHARACTERS) + " characters and this one had " +
            std::to_string(whole) + ": what came after \"..." + kept.substr(space == std::string::npos ? from : space + 1) +
            "\" is not in it. Write that as another note if it matters.";
    }

    //  Room for it: the oldest that is about nothing in particular goes
    //  first, then the oldest. Never the new one.
    std::string gone;
    while (m_notes.size() > 1 && lines().size() > ALL_CHARACTERS){
        size_t oldest = 0;
        for (size_t index = 0; index + 1 < m_notes.size(); index++){
            if (m_notes[index].about.empty()){
                oldest = index;
                break;
            }
        }
        gone += (gone.empty() ? "\"" : ", \"") + one_line(trimmed(m_notes[oldest].line().substr(2)), 100) + "\"";
        m_notes.erase(m_notes.begin() + (ptrdiff_t)oldest);
    }
    if (!gone.empty()){
        result.text += " There was no more room, so this went: " + gone + ".";
    }
    result.text += " (" + std::to_string(lines().size()) + " of " + std::to_string(ALL_CHARACTERS) + " characters in use.)";
    return result;
}

PlayResult Game::evidence(){
    for (const PlayTool& tool : tools()){
        if (tool.name == "look"){
            PlayCall look;
            look.name = tool.name;
            look.input = "{}";
            PlayResult result = run(look);
            result.is_error = false;
            return result;
        }
    }
    PlayResult result;
    result.text = "Screen: " + screen();
    return result;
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

//  The last actions that go along into a conversation that starts over, and how
//  much of what came of them.
const size_t JOURNAL_LINES = 6;
const size_t JOURNAL_CHARACTERS = 240;
//  Of the last one, which the AI has not seen yet: all that a tool returns (a
//  whole conversation in the game).
const size_t JOURNAL_LAST_CHARACTERS = 4000;
//  Of something that the AI was told in between (Host::word_for_ai()), once the
//  conversation starts over.
const size_t WORD_CHARACTERS = 600;
//  Claude ending its turn without a tool call this often in a row ends the
//  session.
const int MAX_NUDGES = 3;

//  How long a call of another AI program waits for the player to give the
//  controller back before it is refused (its client may give up on a call
//  that takes longer). A session through the API waits as long as it takes:
//  that costs nothing.
const double EXTERNAL_WAIT_SECONDS = 20;

//  How long another AI program has for its "done" after the last action, at
//  most (its user waits for the program to stop).
const std::chrono::seconds LAST_TURN_SECONDS(120);
const std::string SESSION_OVER = "The session is over: the program stops listening. Start it again for another goal.";

//  After the last action of a session only "done" is left.
std::string used_up_words(uint64_t actions){
    return "Stopped after " + std::to_string(actions) + " actions, the most this session may take.";
}
const std::string LAST_ACTION_DONE =
    "\nThe program: that was the last action of this session. Nothing more is done but \"done\": call "
    "it now, and say whether the goal is reached.";
PlayResult only_done_is_left(){
    PlayResult result;
    result.is_error = true;
    result.text =
        "Not done: this session may do no more. Only \"done\" is left: call it, and say whether the goal "
        "is reached.";
    return result;
}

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
//  "ran": the call was run (it counts as an action). "takeovers_seen": how many
//  times the player had taken it at the end of the last call.
PlayResult run_call(
    Host& host, Game& game, const PlayCall& call, double max_wait_seconds, bool& ran, uint64_t& takeovers_seen
){
    Takeover* takeover = host.takeover();
    ran = false;
    if (takeover != nullptr && takeover->takeovers() != takeovers_seen){
        takeovers_seen = takeover->takeovers();
        game.player_played();
    }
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

//  What a session keeps while it runs: Claude's notes and the last actions
//  with what came of them. A conversation that starts over
//  begins with them.
struct Kept{
    Notes notes;
    std::deque<std::string> journal;
    //  What the AI was told in between (Host::word_for_ai()).
    std::deque<std::string> words;
    uint64_t actions = 0;
};

//  What somebody wants to tell the AI now (Host::word_for_ai()), as the end of
//  the text that goes to it. Empty: nothing.
std::string word_for_ai(Host& host, std::deque<std::string>& words){
    const std::string word = trimmed(host.word_for_ai());
    if (word.empty()){
        return "";
    }
    host.log("AI Plays: told to the AI: " + one_line(word, 500), COLOR_BLUE);
    words.push_back(one_line(word, WORD_CHARACTERS));
    while (words.size() > WORDS_KEPT){
        words.pop_front();
    }
    return "\n" + word;
}

//  The AI begins to think. (Not while the player has the controller: that game
//  goes on.)
void let_it_think(Host& host, Game& game){
    const Takeover* const takeover = host.takeover();
    if (takeover == nullptr || !takeover->user_has_control()){
        game.ai_thinks();
    }
}

//  A few words on a call, for the log and the journal.
std::string call_words(const PlayCall& call){
    return call.name + " " + one_line(call.input, 120);
}

QJsonObject input_of(const PlayCall& call){
    return QJsonDocument::fromJson(QByteArray(call.input.data(), (qsizetype)call.input.size())).object();
}

//  Whether an AI that says that the goal is reached is asked to check it
//  first: once, and again only when it did something since.
class DoneChecks{
public:
    explicit DoneChecks(const Game& game){
        for (const PlayTool& tool : game.tools()){
            if (tool.only_looks || tool.name == "wait"){
                m_looks.push_back(tool.name);
            }
        }
    }
    //  A call was run.
    void ran(const PlayCall& call){
        if (std::find(m_looks.begin(), m_looks.end(), call.name) == m_looks.end()){
            m_played = true;
            m_says_reached = false;
        }
    }
    //  The AI calls done: what it said before no longer counts.
    void says_done(){
        m_says_reached = false;
    }
    bool asks(Host& host, bool reached, const std::string& summary){
        if (!reached || !host.asks_to_check() || m_asked >= DONE_CHECKS || (m_asked > 0 && !m_played)){
            return false;
        }
        //  (The player has the controller: nothing can be looked at now.)
        const Takeover* const takeover = host.takeover();
        if (takeover != nullptr && takeover->user_has_control()){
            return false;
        }
        m_asked++;
        m_played = false;
        m_says_reached = true;
        m_summary = summary;
        return true;
    }
    //  The session ends in the middle of a check ("why"), and the AI did no
    //  more than look since it said that the goal is reached: that stands.
    void settle(Ending& ending, std::string& why) const{
        if (m_says_reached && !ending.reached){
            ending.reached = true;
            ending.failed = false;
            why = "The AI says the goal is reached. " + m_summary + " (It was checking that when the session ended: " +
                one_line(why, 300) + ")";
        }
    }
    //  "goal" empty: the user gave it to the AI, and the program does not know
    //  it.
    static PlayResult question(Game& game, const std::string& goal){
        PlayResult result = game.evidence();
        const std::string seen = std::move(result.text);
        result.text = "The program: the session is not over yet. Check it first. " +
            (goal.empty() ? std::string("Think of the goal the user gave you, word for word.")
                : "The goal, word for word: \"" + goal + "\".") +
            " What the program sees now: " + seen + "\n" +
            (result.image.empty() ? "" : "The picture shows the screen as it is. ") +
            "Is every part of the goal done, and did you see the game show it? Then call done again. If a part of it "
            "is still open, go on with it. If it cannot be done from here, call done with reached false and say what "
            "is missing.";
        return result;
    }

private:
    //  The tools that do nothing to the game.
    std::vector<std::string> m_looks;
    int m_asked = 0;
    //  Something was done since it was asked the last time.
    bool m_played = false;
    //  It said so, was asked, and has only looked since.
    bool m_says_reached = false;
    std::string m_summary;
};

//  What a conversation begins with.
std::string first_message(
    const Kept& kept, const std::string& goal, const std::string& screen, const std::string& tried,
    const std::string& advice
){
    std::string text = "Goal: " + goal + "\n\n";
    if (kept.actions > 0){
        text += "The program started this conversation over to save tokens, after " +
            std::to_string(kept.actions) + " actions.\n";
        text += kept.notes.empty()
            ? "You wrote no notes down.\n"
            : "Your notes:\n" + kept.notes.lines();
        if (!kept.journal.empty()){
            text += "The last actions before that, with what came of them:\n";
            for (const std::string& line : kept.journal){
                text += "- " + line + "\n";
            }
        }
        if (!kept.words.empty()){
            text += "What you were told while you played, the newest last:\n";
            for (const std::string& word : kept.words){
                text += "- " + word + "\n";
            }
        }
        if (!tried.empty()){
            text += "Tried on the screen as it is now, which was the same again afterwards: " + tried + ".\n";
        }
        text += "\n";
    }
    text += "Screen now: " + screen;
    if (!advice.empty()){
        text += "\nThe program: " + advice;
    }
    return text;
}

}   //  namespace



Ending play(
    Host& host, Game& game, PlaySession& claude,
    const std::string& goal, const Limits& limits
){
    struct WithSession : public Conversation{
        PlaySession& session;

        explicit WithSession(PlaySession& p_session) : session(p_session){}
        virtual void start(const std::string& message) override{ session.start(message); }
        virtual void say(const std::string& message) override{ session.say(message); }
        virtual PlayEvent wait(CancellableScope& scope) override{ return session.wait(scope); }
        virtual void finish(const PlayCall& call, PlayResult result) override{ session.finish(call, std::move(result)); }
        virtual PlayUsage usage() const override{ return session.usage(); }
    } conversation(claude);
    return play(host, game, conversation, goal, limits);
}

Ending play(
    Host& host, Game& game, Conversation& claude,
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
    claude.start(first_message(kept, goal, game.screen(), game.tried(), game.advice()));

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
    //  The AI was told that this conversation is about to start over.
    bool told_to_note = false;
    //  The last action is done: only "done" is left.
    bool last_turn = false;
    //  The request that it came from: calls of that same answer still arrive.
    uint64_t last_request = 0;
    uint64_t takeovers_seen = host.takeover() == nullptr ? 0 : host.takeover()->takeovers();
    DoneChecks checks(game);
    const auto actions_used_up = [&]{ return used_up_words(kept.actions); };
    while (summary.empty()){
        //  The request went out just before (start, say or finish).
        const Clock::time_point asked = Clock::now();
        let_it_think(host, game);
        const PlayEvent event = claude.wait(host.scope());
        thinking = since(asked);
        ending.timing.thought(thinking);
        const PlayUsage usage = counted();
        if (!event.said.empty()){
            host.log(AI_SAYS + one_line(event.said, 600), COLOR_PURPLE);
            host.show(AI_SAYS + event.said, COLOR_WHITE);
        }
        turns++;
        //  A "done" that is here is paid for: it counts, also where a limit
        //  ends the session. (It was thrown away: a rescue that had reached
        //  its goal ended as "Stopped at a cost of ...".)
        const bool says_done = event.kind == PlayEvent::Kind::CALL && event.call.name == "done";
        const bool cost_used_up = limits.max_cost > 0 && usage.cost_usd >= limits.max_cost;
        const std::string cost_words =
            "Stopped at a cost of about " + money(usage.cost_usd) + ", the most this session may cost.";
        if (turns > 2 * limits.max_actions + 20 && !says_done){
            summary = "Stopped: the AI took far more turns than the actions this session may take.";
            ending.cause = Ending::Cause::ACTIONS;
            break;
        }
        if ((cost_used_up || last_turn) && !says_done){
            //  Nothing is run any more. But "done" may come after this call in
            //  the same answer, and after the last action the AI has one more
            //  turn, once the rest of its answer is through.
            const bool more = event.kind == PlayEvent::Kind::CALL &&
                (event.calls_left > 0 || (last_turn && usage.requests == last_request && !cost_used_up));
            if (more){
                host.log("AI Plays: " + call_words(event.call) + " (not done: this session may do no more)", COLOR_ORANGE);
                claude.finish(event.call, only_done_is_left());
                continue;
            }
            summary = cost_used_up ? cost_words : actions_used_up();
            ending.cause = cost_used_up ? Ending::Cause::COST : Ending::Cause::ACTIONS;
            if (!event.message.empty()){
                //  (That last request failed: the actions stand all the same.
                //  Its words are for the log, the summary may go to the chat.)
                host.log("AI Plays: " + one_line(event.message, 300), COLOR_ORANGE);
            }
            break;
        }

        if (event.kind == PlayEvent::Kind::FAILED){
            ending.failed = true;
            ending.cause = Ending::Cause::FAILED;
            summary = "The AI could not be reached, after " + std::to_string(kept.actions) + " actions (" +
                usage_line(usage) + "): " + event.message;
            break;
        }
        if (event.kind == PlayEvent::Kind::REFUSED){
            summary = "The AI declined to go on. " + event.message;
            ending.cause = Ending::Cause::AI_STOPPED;
            break;
        }
        if (event.kind == PlayEvent::Kind::ANSWERED || event.kind == PlayEvent::Kind::CUT_OFF){
            //  A turn without a tool call: it has to call done to end.
            if (++nudges >= MAX_NUDGES){
                summary = "The AI stopped calling tools without saying that it is done.";
                ending.cause = Ending::Cause::AI_STOPPED;
                break;
            }
            claude.say(
                "The program: go on with the goal through the tools. If it is reached, or cannot be reached, "
                "call done." + word_for_ai(host, kept.words)
            );
            continue;
        }

        //  A call.
        nudges = 0;
        const PlayCall& call = event.call;
        if (call.name == "done"){
            const QJsonObject input = input_of(call);
            const bool reached = input.value("reached").toBool(false);
            const std::string said = one_line(input.value("summary").toString().toStdString(), 600);
            checks.says_done();
            //  The host may want Claude to go on (a detour of the chat that
            //  gives up with most of its time left).
            std::string go_on = host.before_done(reached, kept.actions);
            if (!go_on.empty()){
                host.log("AI Plays: done is not taken yet: " + one_line(go_on, 300), COLOR_ORANGE);
                if (last_turn || cost_used_up){
                    //  Nothing is left to go on with. A goal that the host
                    //  does not take for reached is not reached.
                    summary = (last_turn ? actions_used_up() : cost_words) + " The AI said that the goal is " +
                        (reached ? "reached, but the program does not see that: " : "not reached: ") +
                        one_line(reached ? go_on : input.value("summary").toString().toStdString(), 400);
                    ending.cause = last_turn ? Ending::Cause::ACTIONS : Ending::Cause::COST;
                    break;
                }
                PlayResult result;
                result.is_error = true;
                result.text = std::move(go_on) + word_for_ai(host, kept.words);
                claude.finish(call, std::move(result));
                continue;
            }
            //  (With nothing left to go on with, its word is taken.)
            if (!last_turn && !cost_used_up && checks.asks(host, reached, said)){
                host.log("AI Plays: the AI says that the goal is reached: asked to check it.", COLOR_BLUE);
                PlayResult result = DoneChecks::question(game, goal);
                host.log("AI Plays:   " + one_line(result.text, 500) + (result.image.empty() ? "" : " [with a picture]"));
                result.text += word_for_ai(host, kept.words);
                picture_bytes += result.image.size();
                claude.finish(call, std::move(result));
                continue;
            }
            ending.reached = reached;
            if (last_turn){
                //  (It was told to: its actions are used up.)
                ending.cause = Ending::Cause::ACTIONS;
            }
            summary = std::string(ending.reached ? "The AI says the goal is reached. " : "The AI says the goal is not reached. ") +
                said;
            break;
        }
        if (call.name == "note"){
            const QJsonObject input = input_of(call);
            const std::string about = one_line(input.value("about").toString().toStdString(), 40);
            const std::string note = one_line(input.value("text").toString().toStdString(), Notes::NOTE_CHARACTERS);
            PlayResult result = kept.notes.write(
                input.value("text").toString().toStdString(), input.value("about").toString().toStdString()
            );
            if (!result.is_error){
                host.log("The AI's note: " + (about.empty() ? std::string() : about + ": ") + note, COLOR_PURPLE);
            }
            if (result.text.size() > 80){
                //  Cut off, or another one went for it.
                host.log("AI Plays:   " + one_line(result.text, 500));
            }
            result.text += word_for_ai(host, kept.words);
            claude.finish(call, std::move(result));
            continue;
        }

        host.log("AI Plays: " + call_words(call));
        host.show(call_words(call), COLOR_CYAN);
        const Clock::time_point started = Clock::now();
        bool ran = false;
        PlayResult result = run_call(host, game, call, -1, ran, takeovers_seen);
        const double acting = since(started);
        if (ran){
            ending.timing.acted(acting);
            kept.actions++;
            checks.ran(call);
        }
        counted();
        host.log(
            std::string("AI Plays:   ") + (result.is_error ? "(not done) " : "") + one_line(result.text, 500) +
            (result.image.empty() ? "" : " [with a picture]") +
            " (the AI " + seconds_line(thinking) + ", the console " + seconds_line(acting) + ")",
            result.is_error ? COLOR_ORANGE : Color()
        );
        if (ran){
            bool reached = false;
            summary = host.after_action(kept.actions, reached);
            if (!summary.empty()){
                ending.reached = reached;
                ending.cause = Ending::Cause::HOST;
                //  (The word of the AI no longer counts.)
                checks.says_done();
                break;
            }
        }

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
            call_words(call) + " -> " +
            one_line(result.text, starts_over ? JOURNAL_LAST_CHARACTERS : JOURNAL_CHARACTERS) +
            (starts_over && !result.image.empty() ? " (Its picture did not come along: look again.)" : "")
        );
        while (kept.journal.size() > JOURNAL_LINES){
            kept.journal.pop_front();
        }
        //  (In a conversation that starts over it is in the first message.)
        result.text += word_for_ai(host, kept.words);

        if (kept.actions >= limits.max_actions){
            //  It may have been the one that reached the goal: one more turn,
            //  to say so.
            last_turn = true;
            last_request = usage.requests;
            result.text += LAST_ACTION_DONE;
            claude.finish(call, std::move(result));
            continue;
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
            told_to_note = false;
            claude.start(first_message(kept, goal, game.screen(), game.tried(), game.advice()));
            //  The next time it is an action of long ago.
            kept.journal.back() = one_line(kept.journal.back(), JOURNAL_CHARACTERS + 160);
            continue;
        }
        if (!told_to_note && (
            usage.conversation_tokens >= limits.restart_at_tokens / 5 * 4 ||
            picture_bytes >= limits.restart_at_picture_bytes / 5 * 4
        )){
            told_to_note = true;
            result.text +=
                "\nThe program: this conversation starts over soon. Write down now (note) what has to come along.";
        }
        claude.finish(call, std::move(result));
    }

    checks.settle(ending, summary);
    ending.usage = counted();
    ending.actions = kept.actions;
    ending.words = summary;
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
    struct WithServer : public CallsFromOutside{
        McpSession& server;

        explicit WithServer(McpSession& p_server) : server(p_server){}
        virtual uint64_t clients() const override{ return server.clients(); }
        virtual uint64_t given_up() const override{ return server.given_up(); }
        virtual bool wait(CancellableScope& scope, std::chrono::milliseconds timeout, PlayCall& call) override{
            return server.wait(scope, timeout, call);
        }
        virtual void finish(const PlayCall& call, PlayResult result) override{ server.finish(call, std::move(result)); }
    } calls(mcp);
    return serve_external(host, game, calls, limits, idle);
}

Ending serve_external(
    Host& host, Game& game, CallsFromOutside& mcp,
    const Limits& limits, std::chrono::seconds idle
){
    using Clock = std::chrono::steady_clock;
    Ending ending;
    uint64_t actions = 0;
    uint64_t clients_seen = 0;
    uint64_t given_up_seen = 0;
    Clock::time_point last = Clock::now();
    bool called = false;
    //  When the result of the last call went out: that AI program's turn is from
    //  then until the next call.
    Clock::time_point answered;
    bool waiting_for_turn = false;
    uint64_t takeovers_seen = host.takeover() == nullptr ? 0 : host.takeover()->takeovers();
    DoneChecks checks(game);
    //  The last action is done: only "done" is left, and it has to come soon.
    bool last_turn = false;
    const std::chrono::seconds last_turn_idle =
        idle.count() > 0 ? std::min(idle, LAST_TURN_SECONDS) : LAST_TURN_SECONDS;
    ending.unknown = true;
    //  (Only for the log: that AI keeps its own conversation.)
    std::deque<std::string> words;
    let_it_think(host, game);

    std::string summary;
    while (summary.empty()){
        const uint64_t clients = mcp.clients();
        if (clients != clients_seen){
            clients_seen = clients;
            host.log("AI Plays: a client connected (" + std::to_string(clients) + " so far).", COLOR_BLUE);
            //  Somebody is there: the wait for the first call starts over.
            last = Clock::now();
        }
        const uint64_t given_up = mcp.given_up();
        if (given_up != given_up_seen){
            given_up_seen = given_up;
            host.log(
                "AI Plays: the AI program stopped waiting for the answer of a call: it was closed, it cancelled the "
                "call, or its time limit for a tool is too short. AIPlaysAll-Mcp-Connect.txt in the settings folder "
                "says how to raise that limit.",
                COLOR_ORANGE
            );
        }
        if (last_turn && Clock::now() - last >= last_turn_idle){
            summary = used_up_words(actions);
            break;
        }
        PlayCall call;
        if (!mcp.wait(host.scope(), std::chrono::milliseconds(250), call)){
            if (!last_turn && idle.count() > 0 && Clock::now() - last >= idle){
                const int64_t minutes = (idle.count() + 59) / 60;
                summary = std::string(called ? "No call came for " : "No call came in ") + std::to_string(minutes) +
                    (minutes == 1 ? " minute" : " minutes") + ": the program stopped listening.";
            }
            continue;
        }
        if (last_turn && call.name != "done"){
            //  (An AI program may send several calls at once. The time for "done"
            //  runs on.)
            host.log("AI Plays: " + call_words(call) + " (not done: this session may do no more)", COLOR_ORANGE);
            mcp.finish(call, only_done_is_left());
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
            const std::string said = one_line(input.value("summary").toString().toStdString(), 600);
            checks.says_done();
            std::string go_on = host.before_done(reached, actions);
            if (!go_on.empty()){
                host.log("AI Plays: done is not taken yet: " + one_line(go_on, 300), COLOR_ORANGE);
                PlayResult result;
                if (last_turn){
                    //  Nothing is left to go on with. A goal that the host does
                    //  not take for reached is not reached.
                    ending.unknown = false;
                    summary = used_up_words(actions) + " The AI said that the goal is " +
                        (reached ? "reached, but the program does not see that: " + one_line(go_on, 400) : "not reached: " + said);
                    result.text = SESSION_OVER;
                    mcp.finish(call, std::move(result));
                    break;
                }
                result.is_error = true;
                result.text = std::move(go_on) + word_for_ai(host, words);
                mcp.finish(call, std::move(result));
                let_it_think(host, game);
                waiting_for_turn = true;
                answered = Clock::now();
                last = answered;
                continue;
            }
            //  (With nothing left to go on with, its word is taken.)
            if (!last_turn && checks.asks(host, reached, said)){
                host.log("AI Plays: the AI says that the goal is reached: asked to check it.", COLOR_BLUE);
                PlayResult result = DoneChecks::question(game, "");
                host.log("AI Plays:   " + one_line(result.text, 500) + (result.image.empty() ? "" : " [with a picture]"));
                result.text += word_for_ai(host, words);
                mcp.finish(call, std::move(result));
                let_it_think(host, game);
                waiting_for_turn = true;
                answered = Clock::now();
                last = answered;
                continue;
            }
            ending.reached = reached;
            ending.unknown = false;
            summary = std::string(ending.reached ? "The AI says the goal is reached. " : "The AI says the goal is not reached. ") +
                said;
            PlayResult result;
            result.text = SESSION_OVER;
            mcp.finish(call, std::move(result));
            break;
        }

        host.log("AI Plays: " + call_words(call));
        host.show(call_words(call), COLOR_CYAN);
        const Clock::time_point started = Clock::now();
        bool ran = false;
        PlayResult result = run_call(host, game, call, EXTERNAL_WAIT_SECONDS, ran, takeovers_seen);
        const double acting = std::chrono::duration<double>(Clock::now() - started).count();
        if (ran){
            ending.timing.acted(acting);
            actions++;
            checks.ran(call);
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

        result.text += word_for_ai(host, words);
        if (actions >= limits.max_actions){
            //  It may have been the one that reached the goal: one more turn, to
            //  say so.
            last_turn = true;
            result.text += LAST_ACTION_DONE;
        }
        mcp.finish(call, std::move(result));
        let_it_think(host, game);
        answered = Clock::now();
        //  A long call (a battle) is no silence.
        last = answered;
        waiting_for_turn = true;
    }

    checks.settle(ending, summary);
    ending.unknown = ending.unknown && !ending.reached;
    ending.actions = actions;
    if (last_turn){
        ending.cause = Ending::Cause::ACTIONS;
    }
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
