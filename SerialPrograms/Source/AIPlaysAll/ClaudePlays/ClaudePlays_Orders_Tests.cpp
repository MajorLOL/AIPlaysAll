/*  AIPlaysAll AI Plays: tests of playing along with the AI
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Whole sessions with an AI whose turns are written down here, a made-up game,
 *  a voice that writes down what it is given, and a made-up vote.
 *
 */

#include <chrono>
#include <deque>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll/AIPlaysAll_Speaker.h"
#include "ClaudePlays_Orders.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

namespace{

using std::chrono::milliseconds;
using Clock = std::chrono::steady_clock;


//  What is wrong, a line each.
class Failures{
public:
    void check(bool ok, const std::string& what){
        if (!ok){
            m_text += (m_text.empty() ? "" : "\n") + what;
        }
    }
    void same(const std::string& what, const std::string& got, const std::string& expected){
        check(got == expected, what + ": \"" + got + "\", expected \"" + expected + "\"");
    }
    UnitTestResult result() const{
        return m_text.empty() ? UnitTestResult(true) : UnitTestResult(m_text);
    }

private:
    std::string m_text;
};

bool holds(const std::string& text, const std::string& part){
    return text.find(part) != std::string::npos;
}
bool has_tool(const Game& game, const std::string& name){
    for (const PlayTool& tool : game.tools()){
        if (tool.name == name){
            return true;
        }
    }
    return false;
}
PlayCall call(const std::string& name, const std::string& input = "{}"){
    PlayCall out;
    out.name = name;
    out.input = input;
    return out;
}


class PlainHost : public Host{
public:
    virtual void log(const std::string&, Color) override{}
    virtual void show(const std::string& text, Color) override{ shown.push_back(text); }
    virtual void count(uint64_t, const PlayUsage&) override{}
    virtual CancellableScope& scope() override{ return m_scope; }
    virtual bool asks_to_check() const override{ return false; }
    virtual std::string word_for_ai() override{ return std::exchange(word, std::string()); }

    std::vector<std::string> shown;
    std::string word;

private:
    CancellableHolder<CancellableScope> m_scope;
};

class PlainGame : public Game{
public:
    virtual std::vector<PlayTool> tools() const override{
        return {PlayTool{"press", "", "{}"}};
    }
    virtual std::string instructions() const override{ return "Play."; }
    virtual std::string screen() override{ return "A field."; }
    virtual void ai_thinks() override{ thinks++; }
    virtual void player_played() override{ played++; }
    virtual std::string tried() const override{ return "tried"; }
    virtual std::string advice() const override{ return "advice"; }
    virtual PlayResult run(const PlayCall& given) override{
        PlayResult result;
        result.text = given.name + " done.";
        result.is_error = given.name != "press";
        return result;
    }

    int thinks = 0;
    int played = 0;
};

class WrittenVoice : public Voice{
public:
    virtual void say(const std::string& text, bool important) override{
        said.push_back((important ? "! " : "") + text);
        if (heard){
            heard(text);
        }
    }
    virtual void wait_until_said(CancellableScope&, milliseconds) override{}

    std::vector<std::string> said;
    std::function<void(const std::string& text)> heard;
};

class MadeUpVote : public VoteSource{
public:
    virtual std::optional<Twitch::Choice> waiting() const override{ return won; }
    virtual int64_t begin() override{
        won.reset();
        left = 120000;
        return left;
    }
    virtual int64_t remaining_ms() const override{ return left; }
    virtual bool stop_asked() const override{ return stop; }
    virtual void end(bool reached, bool timed_out, bool stopped, const std::string& note, double usd) override{
        ended += std::string(reached ? "reached " : "") + (timed_out ? "late " : "") + (stopped ? "stopped " : "") + note +
            " " + money(usd) + ";";
        stop = false;
    }
    virtual void refuse(const std::string& note) override{
        won.reset();
        refused = note;
    }
    virtual void thought(const std::string& text) override{ thoughts += text + ";"; }

    void vote(const std::string& idea){
        Twitch::Choice choice;
        choice.idea = idea;
        choice.by = "somebody";
        won = std::move(choice);
    }

    std::optional<Twitch::Choice> won;
    int64_t left = 0;
    bool stop = false;
    std::string ended;
    std::string refused;
    std::string thoughts;
};

//  Each turn: what the AI says and calls. What it gets is kept.
class WrittenAi : public Conversation{
public:
    void turn(const std::string& said, const PlayCall& next, std::function<void()> before = nullptr){
        m_turns.push_back(Turn{said, next, std::move(before)});
    }
    virtual void start(const std::string&) override{}
    virtual void say(const std::string& message) override{ got.push_back(message); }
    virtual PlayEvent wait(CancellableScope&) override{
        PlayEvent event;
        event.kind = PlayEvent::Kind::ANSWERED;
        if (!m_turns.empty()){
            Turn turn = std::move(m_turns.front());
            m_turns.pop_front();
            if (turn.before){
                turn.before();
            }
            event.kind = PlayEvent::Kind::CALL;
            event.said = turn.said;
            event.call = turn.next;
        }
        m_usage.requests++;
        m_usage.cost_usd += 0.01;
        return event;
    }
    virtual void finish(const PlayCall&, PlayResult result) override{ got.push_back(result.text); }
    virtual PlayUsage usage() const override{ return m_usage; }

    std::vector<std::string> got;

private:
    struct Turn{
        std::string said;
        PlayCall next;
        std::function<void()> before;
    };
    std::deque<Turn> m_turns;
    PlayUsage m_usage;
};


class Test_OrderBook : public UnitTest{
public:
    Test_OrderBook()
        : UnitTest("AIPlaysAll::ClaudePlays Orders - what waits for the AI, and how it is told")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;
        using Given = OrderBook::Given;

        OrderBook book;
        failures.check(book.give("  \n ") == Given::EMPTY, "white space is no order");
        failures.check(book.give("before the start") == Given::YES, "an order before the start");
        failures.check(!book.state().playing && book.state().waiting == 1, "it waits");
        book.session_begins();
        failures.check(book.state().playing && book.state().waiting == 1, "it is still there after the start");
        failures.check(book.give("go  left,\nthen \"up\"") == Given::YES, "another one");
        const Clock::time_point now = Clock::now();
        std::vector<Order> orders = book.take();
        failures.same(
            "both", orders_text(orders, now),
            "The player says: \"before the start\"\nThe player says: \"go left, then 'up'\""
        );
        failures.same("the page", book.state().last, "go left, then \"up\"");
        failures.check(book.take().empty() && orders_text({}, now).empty(), "each is given once");
        failures.same(
            "an old one", orders_text({orders[0]}, now + std::chrono::seconds(200)),
            "The player said, 3 minutes ago: \"before the start\""
        );

        failures.check(book.give(std::string(3000, 'x')) == Given::YES, "a long one");
        failures.check(book.take()[0].text.size() <= OrderBook::MOST_CHARACTERS + 3, "is cut");
        for (size_t index = 0; index < OrderBook::MOST_WAITING; index++){
            failures.check(book.give("again") == Given::YES, "there is room");
        }
        failures.check(book.give("again") == Given::TOO_MANY, "and then no more");
        book.asks("Left or right?");
        failures.same("the question", book.state().question, "Left or right?");
        book.session_ends();
        const OrderBook::State state = book.state();
        failures.check(
            !state.playing && state.waiting == 0 && state.lost == OrderBook::MOST_WAITING && state.question.empty() && state.last.empty(),
            "nothing is left after the end"
        );
        book.session_begins();
        failures.check(book.state().lost == 0, "a new session");
        return failures.result();
    }
};


class Test_PlayerSide : public UnitTest{
public:
    Test_PlayerSide()
        : UnitTest("AIPlaysAll::ClaudePlays Orders - the player talks with the AI")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;
        PlainHost host;
        PlainGame game;
        OrderBook book;
        const std::string reached = R"({"reached":true,"summary":"There."})";

        {
            //  Without a voice and a vote: only orders.
            PlayerSide::Parts parts;
            parts.orders = &book;
            PlayerSide side(host, game, parts);
            failures.check(side.game().tools().size() == 1, "no tools of its own");
            failures.check(
                holds(side.game().instructions(), "Play.") && holds(side.game().instructions(), "The player says: ...") &&
                !holds(side.game().instructions(), "voice") && !holds(side.game().instructions(), "Viewers"),
                "the instructions"
            );
            failures.check(side.game().run(call("tell_player", R"({"text":"x"})")).is_error, "there is no such tool");
            side.game().ai_thinks();
            side.game().player_played();
            failures.check(
                game.thinks == 1 && game.played == 1 && side.game().screen() == "A field." && side.game().tried() == "tried" &&
                side.game().advice() == "advice" && holds(side.game().evidence().text, "A field."),
                "the rest goes to the game"
            );

            WrittenAi ai;
            ai.turn("I go up.", call("press"), [&]{ book.give("go down"); });
            ai.turn("", call("press"), [&]{ host.word = "Another word."; });
            //  Told something in the same moment: it is not over.
            ai.turn("", call("done", reached), [&]{ book.give("and now left"); });
            ai.turn("", call("press"));
            ai.turn("", call("done", reached));
            const Ending ending = play(side.host(), side.game(), ai, "Go.", Limits());
            failures.check(ending.reached && ending.actions == 3 && ai.got.size() == 4, "the session: " + ending.summary);
            if (ai.got.size() == 4){
                failures.same("an order", ai.got[0], "press done.\nThe player says: \"go down\"");
                failures.same("the host's own word", ai.got[1], "press done.\nAnother word.");
                failures.same(
                    "an order at the end", ai.got[2],
                    "Not over yet: the player told you something in the meantime.\nThe player says: \"and now left\""
                );
                failures.same("nothing", ai.got[3], "press done.");
            }
        }
        failures.check(!book.state().playing, "the session is over for the page");

        {
            //  Aloud.
            WrittenVoice voice;
            PlayerSide::Parts parts;
            parts.orders = &book;
            parts.voice = &voice;
            PlayerSide side(host, game, parts);
            failures.check(has_tool(side.game(), "tell_player") && has_tool(side.game(), "wait_for_player"), "its tools");
            failures.check(!has_tool(side.game(), "viewers_wish_done"), "no vote");
            failures.check(holds(side.game().instructions(), "may not see the screen"), "the AI knows");
            voice.heard = [&](const std::string& text){
                if (text == "Grass, fire or water?"){
                    failures.same("the page has the question", book.state().question, text);
                    book.give("fire");
                }
            };
            host.shown.clear();
            WrittenAi ai;
            ai.turn("**A lab.** Three balls on a table.", call("tell_player", R"({"text":"You are in a lab."})"));
            ai.turn("", call("wait_for_player", R"({"question":"Grass, fire or water?"})"));
            ai.turn("", call("wait_for_player", R"({"question":" "})"));
            ai.turn("", call("wait_for_player", R"({"question":"Sure?"})"), [&]{ book.give("hurry"); });
            ai.turn("", call("tell_player"));
            ai.turn("", call("done", reached));
            const Ending ending = play(side.host(), side.game(), ai, "Go.", Limits());
            failures.check(ending.reached && ai.got.size() == 5, "the session aloud: " + ending.summary);
            if (ai.got.size() == 5){
                failures.same("said", ai.got[0], "Said.");
                failures.same("answered", ai.got[1], "The player answered.\nThe player says: \"fire\"");
                failures.check(holds(ai.got[2], "was empty"), "no question");
                failures.check(holds(ai.got[3], "Not asked") && holds(ai.got[3], "\"hurry\""), "the player was first: " + ai.got[3]);
                failures.check(holds(ai.got[4], "was empty"), "no text");
            }
            failures.check(
                voice.said.size() == 5 && voice.said[0] == "A lab. Three balls on a table." && voice.said[1] == "! You are in a lab." &&
                voice.said[2] == "! Grass, fire or water?",
                "what the voice got"
            );
            failures.check(!host.shown.empty() && host.shown[0] == "AI: **A lab.** Three balls on a table.", "and the video");
        }

        {
            //  Stop ends a question at once.
            WrittenVoice voice;
            PlainHost stopped;
            PlayerSide::Parts parts;
            parts.orders = &book;
            parts.voice = &voice;
            parts.external = true;
            PlayerSide side(stopped, game, parts);
            failures.check(holds(side.game().instructions(), "It cannot hear"), "another AI program knows");
            voice.heard = [&](const std::string&){ stopped.scope().cancel(); };
            bool cancelled = false;
            const Clock::time_point start = Clock::now();
            try{
                side.game().run(call("wait_for_player", R"({"question":"Now?"})"));
            }catch (OperationCancelledException&){
                cancelled = true;
            }
            failures.check(cancelled && Clock::now() - start < std::chrono::seconds(5), "stopped");
            failures.check(book.state().question.empty(), "the question is gone from the page");
        }
        return failures.result();
    }
};


class Test_ViewerWishes : public UnitTest{
public:
    Test_ViewerWishes()
        : UnitTest("AIPlaysAll::ClaudePlays Orders - the viewers vote")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;
        const std::string text = wish_text("fight the \"next\" trainer", 5 * 60 * 1000);
        failures.check(
            holds(text, "The viewers voted for: \"fight the 'next' trainer\"") && holds(text, "strangers") && holds(text, "never if") &&
            holds(text, "5:00"),
            "the wish: " + text
        );
        failures.check(wish_text(std::string(400, 'x'), 1000).size() <= 600, "it fits in what a session keeps");

        PlainHost host;
        PlainGame game;
        OrderBook book;
        MadeUpVote vote;
        {
            PlayerSide::Parts parts;
            parts.orders = &book;
            parts.votes = &vote;
            PlayerSide side(host, game, parts);
            failures.check(has_tool(side.game(), "viewers_wish_done") && !has_tool(side.game(), "tell_player"), "its tool");
            failures.check(holds(side.game().instructions(), "They are strangers."), "the AI knows");

            WrittenAi ai;
            ai.turn("One.", call("viewers_wish_done", R"({"reached":true})"));
            ai.turn("", call("press"), [&]{ vote.vote("release the starter"); });
            ai.turn("", call("press"), [&]{ vote.vote("walk to the lake"); });
            ai.turn("To the lake.", call("press"));
            ai.turn("", call("viewers_wish_done", R"({"reached":true})"));
            ai.turn("", call("press"), [&]{ vote.vote("jump"); });
            ai.turn("", call("press"), [&]{ vote.left = 0; });
            ai.turn("", call("press"), [&]{ vote.vote("jump again"); });
            ai.turn("", call("press"), [&]{ vote.stop = true; });
            ai.turn("", call("press"), [&]{ vote.vote("sing"); });
            ai.turn("", call("done", R"({"reached":true,"summary":"There."})"));
            const Ending ending = play(side.host(), side.game(), ai, "Go.", Limits());
            failures.check(ending.reached && ai.got.size() == 10, "the session: " + ending.summary);
            if (ai.got.size() == 10){
                failures.check(holds(ai.got[0], "no wish"), "none yet");
                failures.same("a forbidden one is not told", ai.got[1], "press done.");
                failures.check(holds(vote.refused, "\"release the starter\" is not allowed") && holds(vote.refused, "!rules"), "refused: " + vote.refused);
                failures.check(holds(ai.got[2], "press done.\nThe viewers voted for: \"walk to the lake\""), "told: " + ai.got[2]);
                failures.same("once", ai.got[3], "press done.");
                failures.check(holds(ai.got[4], "The viewers are told"), "done");
                failures.check(holds(ai.got[6], "the time for the wish of the viewers is up"), "late: " + ai.got[6]);
                failures.check(holds(ai.got[8], "a moderator took it back"), "taken back: " + ai.got[8]);
            }
            failures.same("only what it said meanwhile", vote.thoughts, "To the lake.;");
        }
        failures.same(
            "for the chat", vote.ended,
            "reached The AI did it. $0.02;late The time is up. $0.01;stopped A moderator ended it. $0.01;stopped The program stopped. $0.01;"
        );
        return failures.result();
    }
};


}   //  namespace


void add_tests_Orders(UnitTestDatabase& database){
    database.add<Test_OrderBook>();
    database.add<Test_PlayerSide>();
    database.add<Test_ViewerWishes>();
}


}
}
}
