/*  AIPlaysAll AI Plays: tests of the session
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A whole session with an AI whose calls are written down here, a made-up
 *  game that can stand still and be put back, and made-up memory. (The self-test
 *  of the program plays one through the real connection to an AI.)
 *
 */

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "ClaudePlays_AnyGame.h"
#include "ClaudePlays_Engine.h"
#include "ClaudePlays_Expert.h"
#include "ClaudePlays_Takeover.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

namespace{


using std::chrono::milliseconds;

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

std::string joined(const std::vector<std::string>& list){
    std::string text;
    for (const std::string& item : list){
        text += (text.empty() ? "" : "; ") + item;
    }
    return text;
}
bool holds(const std::string& text, const std::string& part){
    return text.find(part) != std::string::npos;
}


class TestHost : public Host{
public:
    virtual void log(const std::string& text, Color) override{ lines.push_back(text); }
    virtual void show(const std::string&, Color) override{}
    virtual void count(uint64_t, const PlayUsage&) override{}
    virtual CancellableScope& scope() override{ return m_scope; }
    virtual Takeover* takeover() override{ return player; }
    virtual bool asks_to_check() const override{ return checks; }
    virtual std::string word_for_ai() override{
        asked++;
        if (words.empty()){
            return "";
        }
        const std::string word = words.front();
        words.pop_front();
        return word;
    }

    std::vector<std::string> lines;
    std::deque<std::string> words;
    int asked = 0;
    bool checks = false;
    Takeover* player = nullptr;

private:
    CancellableHolder<CancellableScope> m_scope;
};


//  An AI whose calls are written down beforehand. What it gets is kept.
class WrittenAi : public Conversation, public CallsFromOutside{
public:
    void calls(const std::string& name, const std::string& input = "{}"){
        PlayCall call;
        call.id = std::to_string(m_calls.size());
        call.name = name;
        call.input = input;
        m_calls.push_back(call);
    }

    virtual void start(const std::string& message) override{
        messages.push_back(message);
        conversation = 0;
    }
    virtual void say(const std::string& message) override{
        messages.push_back(message);
    }
    virtual PlayEvent wait(CancellableScope&) override{
        if (thinks){
            thinks();
        }
        conversation += tokens_a_turn;
        PlayEvent event;
        if (m_calls.empty()){
            event.kind = PlayEvent::Kind::ANSWERED;
            return event;
        }
        event.kind = PlayEvent::Kind::CALL;
        event.call = m_calls.front();
        m_calls.pop_front();
        return event;
    }
    virtual bool wait(CancellableScope&, milliseconds, PlayCall& call) override{
        if (thinks){
            thinks();
        }
        if (m_calls.empty()){
            return false;
        }
        call = m_calls.front();
        m_calls.pop_front();
        return true;
    }
    virtual void finish(const PlayCall&, PlayResult result) override{
        results.push_back(std::move(result));
    }
    virtual PlayUsage usage() const override{
        PlayUsage usage;
        usage.conversation_tokens = conversation;
        return usage;
    }
    virtual uint64_t clients() const override{ return 1; }
    virtual uint64_t given_up() const override{ return 0; }

    std::vector<std::string> messages;
    std::vector<PlayResult> results;
    //  While it thinks.
    std::function<void()> thinks;
    uint64_t tokens_a_turn = 0;
    uint64_t conversation = 0;

private:
    std::deque<PlayCall> m_calls;
};


//  A game that only writes down what is asked of it.
class WrittenGame : public Game{
public:
    virtual std::vector<PlayTool> tools() const override{
        return {PlayTool{"press", "Presses.", R"({"type":"object","properties":{}})"}};
    }
    virtual std::string instructions() const override{ return "A game."; }
    virtual std::string screen() override{ return "a screen."; }
    virtual void ai_thinks() override{ did.push_back("thinks"); }
    virtual PlayResult run(const PlayCall& call) override{
        did.push_back(call.name);
        PlayResult result;
        result.text = "Pressed.";
        return result;
    }

    std::vector<std::string> did;
};


class Test_EngineWords : public UnitTest{
public:
    Test_EngineWords()
        : UnitTest("AIPlaysAll::ClaudePlays Engine - the game waits while the AI thinks, and the AI is told what somebody says")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;

        {
            TestHost host;
            host.words = {"The player says: go left.", "", "", "The viewers want: a jump."};
            WrittenGame game;
            WrittenAi ai;
            ai.calls("press");
            ai.calls("note", R"({"text":"Here."})");
            ai.calls("press");
            ai.calls("press");
            ai.calls("done", R"({"reached":true,"summary":"There."})");
            const Ending ending = play(host, game, ai, "A goal.", Limits());
            failures.check(ending.reached && ending.actions == 3, "the session: " + ending.summary);
            failures.same("the pauses", joined(game.did), "thinks; press; thinks; thinks; press; thinks; press; thinks");
            failures.check(ai.results.size() == 4, "4 results");
            if (ai.results.size() == 4){
                failures.same("an order", ai.results[0].text, "Pressed.\nThe player says: go left.");
                failures.check(!holds(ai.results[1].text, "says"), "a note: " + ai.results[1].text);
                failures.same("no order", ai.results[2].text, "Pressed.");
                failures.same("a vote", ai.results[3].text, "Pressed.\nThe viewers want: a jump.");
            }
            failures.check(
                std::count_if(host.lines.begin(), host.lines.end(), [](const std::string& line){
                    return holds(line, "told to the AI: ");
                }) == 2,
                "both are in the log"
            );
        }

        {
            //  The conversation starts over at every call: the last five come
            //  along, and one is not told twice.
            TestHost host;
            for (int c = 1; c <= 6; c++){
                host.words.push_back("The player says: number " + std::to_string(c) + ".");
            }
            WrittenGame game;
            WrittenAi ai;
            ai.tokens_a_turn = 1000;
            for (int c = 0; c < 6; c++){
                ai.calls("press");
            }
            ai.calls("done", R"({"reached":false,"summary":"No."})");
            Limits limits;
            limits.restart_at_tokens = 1000;
            play(host, game, ai, "A goal.", limits);
            failures.check(ai.messages.size() == 7 && ai.results.empty(), "it started over 6 times");
            if (ai.messages.size() == 7){
                failures.check(!holds(ai.messages[0], "told"), "nothing was told at first");
                failures.check(holds(ai.messages[1], "What you were told while you played, the newest last:\n- The player says: number 1.\n"), "the first: " + ai.messages[1]);
                const std::string& last = ai.messages[6];
                failures.check(!holds(last, "number 1.") && holds(last, "- The player says: number 2.\n- The player says: number 3."), "the last five: " + last);
                failures.check(holds(last, "number 6."), "the newest: " + last);
                failures.check(last.find("number 6.") == last.rfind("number 6."), "once: " + last);
            }
        }

        {
            //  The player has the controller: the game goes on under his hands,
            //  and stands still again once the AI has it back.
            struct GivingHost : public TestHost{
                virtual void show(const std::string& text, Color) override{
                    if (holds(text, "You have the controller")){
                        player->give_back();
                    }
                }
            } host;
            Takeover player(0);
            host.player = &player;
            WrittenGame game;
            WrittenAi ai;
            int turn = 0;
            ai.thinks = [&]{
                turn++;
                if (turn == 1){
                    //  A key, and let go. (The first call waits then, until the
                    //  host above gives the controller back.)
                    player.user_input(false);
                    player.user_input(true);
                }
            };
            for (int c = 0; c < 2; c++){
                ai.calls("press");
            }
            ai.calls("done", R"({"reached":true,"summary":"There."})");
            play(host, game, ai, "A goal.", Limits());
            failures.same("the pauses with a player", joined(game.did), "thinks; thinks; press; thinks");
        }

        {
            //  Another AI program plays.
            TestHost host;
            host.words = {"The player says: go left."};
            WrittenGame game;
            WrittenAi ai;
            ai.calls("press");
            ai.calls("press");
            ai.calls("done", R"({"reached":true,"summary":"There."})");
            const Ending ending = serve_external(host, game, static_cast<CallsFromOutside&>(ai), Limits(), std::chrono::seconds(5));
            failures.check(ending.reached && ending.actions == 2, "the calls from outside: " + ending.summary);
            failures.same("the pauses with calls from outside", joined(game.did), "thinks; press; thinks; press; thinks");
            failures.check(ai.results.size() == 3, "3 results");
            if (ai.results.size() == 3){
                failures.same("an order from outside", ai.results[0].text, "Pressed.\nThe player says: go left.");
                failures.same("only once", ai.results[1].text, "Pressed.");
            }
        }
        return failures.result();
    }
};


class Test_EngineLastAction : public UnitTest{
public:
    Test_EngineLastAction()
        : UnitTest("AIPlaysAll::ClaudePlays Engine - after the last action the AI may still say whether the goal is reached")
    {}

    //  A host that sees by itself that the goal is not reached.
    struct SeeingHost : public TestHost{
        virtual std::string before_done(bool, uint64_t) override{ return "The battle is still on."; }
    };

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;
        const std::string SAYS_REACHED = R"({"reached":true,"summary":"There."})";
        const std::string SAYS_NOT = R"({"reached":false,"summary":"The door is shut."})";
        const std::string LEFT = "call it now, and say whether the goal is reached.";
        Limits limits;
        limits.max_actions = 2;

        //  The program's own conversation with an AI, and calls from another AI
        //  program: the same.
        for (const bool outside : {false, true}){
            const std::string who = outside ? "from outside: " : "own: ";
            const auto session = [&](TestHost& host, WrittenGame& game, WrittenAi& ai){
                return outside
                    ? serve_external(host, game, static_cast<CallsFromOutside&>(ai), limits, std::chrono::seconds(1))
                    : play(host, game, ai, "A goal.", limits);
            };
            const auto pressed = [](const WrittenGame& game){
                return std::count(game.did.begin(), game.did.end(), "press");
            };

            {
                //  The last action was the one that reached it.
                TestHost host;
                host.checks = true;
                WrittenGame game;
                WrittenAi ai;
                ai.calls("press");
                ai.calls("press");
                ai.calls("done", SAYS_REACHED);
                const Ending ending = session(host, game, ai);
                failures.check(
                    ending.reached && !ending.unknown && ending.actions == 2 && ending.cause == Ending::Cause::ACTIONS &&
                    holds(ending.summary, "The AI says the goal is reached. There."),
                    who + "reached with the last action: " + ending.summary
                );
                failures.check(ai.results.size() >= 2 && holds(ai.results[1].text, LEFT), who + "it is told that done is left");
            }
            {
                //  Not reached: its reason is in the summary.
                TestHost host;
                WrittenGame game;
                WrittenAi ai;
                ai.calls("press");
                ai.calls("press");
                ai.calls("done", SAYS_NOT);
                const Ending ending = session(host, game, ai);
                failures.check(
                    !ending.reached && !ending.unknown && holds(ending.summary, "The door is shut."),
                    who + "not reached: " + ending.summary
                );
            }
            {
                //  The host sees that it is not.
                SeeingHost host;
                WrittenGame game;
                WrittenAi ai;
                ai.calls("press");
                ai.calls("press");
                ai.calls("done", SAYS_REACHED);
                const Ending ending = session(host, game, ai);
                failures.check(
                    !ending.reached && !ending.unknown && holds(ending.summary, "the program does not see that: The battle is still on."),
                    who + "the host's word counts: " + ending.summary
                );
            }
            {
                //  It goes on instead: nothing is run any more, and it ends.
                TestHost host;
                WrittenGame game;
                WrittenAi ai;
                for (int c = 0; c < 4; c++){
                    ai.calls("press");
                }
                const Ending ending = session(host, game, ai);
                failures.check(
                    pressed(game) == 2 && ending.actions == 2 && !ending.reached && ending.unknown == outside &&
                    ending.summary.rfind("Stopped after 2 actions, the most this session may take.", 0) == 0,
                    who + "it goes on: " + ending.summary + " (" + joined(game.did) + ")"
                );
            }
        }
        {
            //  Another AI program sends several calls at once: "done" still counts.
            TestHost host;
            WrittenGame game;
            WrittenAi ai;
            for (int c = 0; c < 3; c++){
                ai.calls("press");
            }
            ai.calls("done", SAYS_REACHED);
            const Ending ending = serve_external(host, game, static_cast<CallsFromOutside&>(ai), limits, std::chrono::seconds(1));
            failures.check(ending.reached && ending.actions == 2, "calls at once: " + ending.summary);
            failures.check(
                ai.results.size() == 4 && ai.results[2].is_error && holds(ai.results[2].text, "Only \"done\" is left"),
                "the call after the last one is refused"
            );
        }
        return failures.result();
    }
};



//  A made-up emulator with a made-up game: the player is a white bar on a dark
//  screen, that goes to the right while RIGHT is held, a pixel a frame, and
//  falls (a second bar that goes down) in the 20 frames after an A.
class MadeUpEmulator : public PlayConsole{
public:
    struct State{
        int x = 0;
        int y = 0;
        int falls = 0;
        int frames = 0;
    };

    virtual const PadLayout& layout() const override{ return game_boy_layout(); }
    virtual void hold(const PadInput& input, milliseconds duration) override{
        std::string line = "hold";
        const int frames = (int)(duration.count() + 8) / 17;
        for (const std::string& button : input.buttons){
            line += " " + button;
            if (button == "A"){
                state.falls = 20;
            }
        }
        did.push_back(line + " " + std::to_string(duration.count()));
        run_frames(frames, std::count(input.buttons.begin(), input.buttons.end(), "RIGHT") > 0);
    }
    virtual void mash(const std::string& button, milliseconds duration) override{
        did.push_back("mash " + button);
        run_frames((int)duration.count() / 17, false);
    }
    virtual void wait(milliseconds duration) override{
        did.push_back("wait " + std::to_string(duration.count()));
        run_frames((int)(duration.count() + 8) / 17, false);
    }
    virtual bool screen(const std::function<void(const ImageViewRGB32&)>& use) override{
        const size_t WIDTH = 320;
        const size_t HEIGHT = 288;
        std::vector<uint32_t> pixels(WIDTH * HEIGHT, 0xff204060);
        for (size_t row = 0; row < HEIGHT; row++){
            for (size_t column = 0; column < 40; column++){
                pixels[row * WIDTH + ((size_t)state.x * 2 + column) % WIDTH] = 0xffd0d8e8;
            }
        }
        for (size_t row = 0; row < 40; row++){
            std::fill_n(pixels.begin() + (ptrdiff_t)(((size_t)state.y * 4 + row) % HEIGHT * WIDTH), WIDTH, 0xffe0a040);
        }
        use(ImageViewRGB32(pixels.data(), WIDTH * sizeof(uint32_t), WIDTH, HEIGHT));
        return true;
    }
    virtual std::string read_text(const ImageViewRGB32&) override{ return "SCORE 10\n"; }

    virtual GameBus* bus() override{ return with_memory ? &memory : nullptr; }
    virtual bool stand_still() override{
        if (!can_stand_still){
            return false;
        }
        if (did.empty() || did.back() != "still"){
            did.push_back("still");
        }
        return true;
    }
    virtual bool can_go_back() const override{ return true; }
    virtual bool keep_place(size_t slot) override{
        kept[slot] = state;
        return keeps;
    }
    virtual bool go_back(size_t slot) override{
        did.push_back("back to " + std::to_string(slot));
        state = kept[slot];
        write();
        return true;
    }

    State state;
    std::vector<std::string> did;
    MadeUpBus memory;
    bool with_memory = true;
    bool can_stand_still = true;
    bool keeps = true;

private:
    void run_frames(int frames, bool right){
        for (int c = 0; c < frames; c++){
            state.frames++;
            state.x += right ? 1 : 0;
            if (state.falls > 0){
                state.falls--;
                state.y++;
            }
        }
        write();
    }
    void write(){
        memory.set8(0xc000, (uint8_t)state.x);
        memory.set8(0xc001, (uint8_t)state.y);
    }

    State kept[PLACES];
};

//  What the program would know of that game.
class MadeUpExpert : public GameExpert{
public:
    explicit MadeUpExpert(GameBus& bus) : m_bus(bus){}

    virtual std::string name() const override{ return "Made up"; }
    virtual std::string instructions() const override{ return "The bar goes to the right."; }
    virtual std::vector<PlayTool> tools() const override{
        const std::string nothing = R"({"type":"object","properties":{}})";
        PlayTool map{"map", "A map.", nothing};
        map.only_looks = true;
        return {PlayTool{"run_right", "Runs.", nothing}, map};
    }
    virtual std::string sees() override{
        read();
        return "x " + std::to_string(m_bus.read8(0xc000)) + ", y " + std::to_string(m_bus.read8(0xc001)) + ".";
    }
    virtual std::string advice() override{
        read();
        return "Go right.";
    }
    virtual PlayResult run(const PlayCall& call, PlayConsole& console) override{
        PlayResult result;
        if (call.name == "map"){
            result.text = "The map.";
            return result;
        }
        PadInput pad;
        pad.buttons = {"RIGHT"};
        console.hold(pad, milliseconds(170));
        console.settle();
        read();
        result.text = "Ran.";
        return result;
    }
    virtual void player_played() override{ told++; }

    bool gone = false;
    int told = 0;

private:
    void read() const{
        if (gone){
            throw ConnectionException(nullptr, "gone");
        }
    }

    GameBus& m_bus;
};


class Test_EngineStandsStill : public UnitTest{
public:
    Test_EngineStandsStill()
        : UnitTest("AIPlaysAll::ClaudePlays AnyGame - a game that stands still, that can be put back, and that the program knows")
    {}

    static PlayCall call(const std::string& name, const std::string& input = "{}"){
        PlayCall made;
        made.name = name;
        made.input = input;
        return made;
    }

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures;
        MadeUpEmulator console;
        std::shared_ptr<MadeUpExpert> expert = std::make_shared<MadeUpExpert>(console.memory);
        GameFacts facts;
        facts.name = "a game made up for the test";
        facts.notes = "It is a race. The race goes on while the AI thinks: prefer holding a button. A is gas.";
        AnyGameOptions options;
        options.stand_still = true;
        options.go_back = true;

        {
            AnyGame game(console, facts, options, expert);
            const auto runs = [&](const std::string& name, const std::string& input, const std::string& text, const std::string& did){
                console.did.clear();
                const PlayResult result = game.run(call(name, input));
                failures.same(name + " " + input, result.text, text);
                failures.same(name + " on the console", joined(console.did), did);
            };

            const std::string told = game.instructions();
            failures.check(holds(told, "stands still while you think") && !holds(told, "goes on while the AI thinks"), "the pause is told: " + told);
            failures.check(holds(told, "- It is a race. A is gas.\n"), "the other notes stay");
            failures.check(holds(told, "What the program knows of this game\nThe bar goes to the right."), "the expert's instructions");
            failures.check(holds(told, "\"The game, from its memory: ...\""), "where the memory is told");
            failures.check(holds(told, "go_back undoes"), "going back is told");
            std::string names;
            for (const PlayTool& tool : game.tools()){
                names += tool.name + " ";
            }
            failures.same("the tools", names, "look read_text press hold mash wait go_back run_right map ");
            failures.same("the advice", game.advice(), "Go right.");

            game.ai_thinks();
            failures.same("the AI thinks", joined(console.did), "still");
            const std::string first = game.screen();
            failures.check(holds(first, "the game stands still until you act") && holds(first, "\nThe game, from its memory: x 0, y 0."), "the first screen: " + first);
            failures.check(console.state.frames == 0, "a look does not let it go on");
            runs("look", "{}", "Screen: the game stands still now. [A picture of the screen.]\nThe game, from its memory: x 0, y 0.", "still");

            //  Exactly that long, and not a frame more.
            runs("hold", R"({"buttons":["RIGHT"],"ms":340})",
                "Held RIGHT for 340 ms. Screen: 22% of the picture differs from before the action; the game stands still now.\n"
                "The game, from its memory: x 20, y 0.",
                "still; hold RIGHT 340; still"
            );
            failures.check(console.state.frames == 20, "20 frames ran");
            //  A press lets it run on for the gap, and the end of that is
            //  watched: the bar still falls.
            runs("press", R"({"buttons":["B","A"]})",
                "Pressed B, A. Screen: 28% of the picture differs from before the action; the game stands still now, in the middle "
                "of something (17% of the picture changed in its last 0.2 s).\n"
                "The game, from its memory: x 20, y 20.",
                "still; hold B 150; wait 300; hold A 150; wait 100; wait 200; still"
            );
            runs("wait", R"({"ms":17})",
                "Waited 17 ms. Screen: the same as before the action; the game stands still now.\nThe game, from its memory: x 20, y 20.",
                "still; wait 17; still"
            );
            runs("map", "{}", "The map.", "still");
            runs("run_right", R"({"look":"the moon"})",
                "Ran. Screen: 11% of the picture differs from before the action; the game stands still now.\n"
                "The game, from its memory: x 30, y 20.",
                "still; hold RIGHT 170; still"
            );

            //  Two actions back: before the wait (17 ms).
            const int frames = console.state.frames;
            console.did.clear();
            const PlayResult back = game.run(call("go_back", R"({"actions":2})"));
            failures.check(
                !back.is_error &&
                holds(back.text, "The game is back to how it was before your last 2 actions. Undone: wait {\"ms\":17}, run_right") &&
                holds(back.text, "x 20, y 20."),
                "two back: " + back.text
            );
            failures.same("two back on the console", joined(console.did), "still; back to 2; still");
            failures.check(console.state.frames == frames - 11 && expert->told == 1, "the frames of before");
            //  And further, more than there is.
            const PlayResult start = game.run(call("go_back", R"({"actions":7})"));
            failures.check(holds(start.text, "your last 2 actions (as far back as it goes)") && console.state.frames == 0, "to the start: " + start.text);
            const PlayResult nothing = game.run(call("go_back"));
            failures.check(nothing.is_error && holds(nothing.text, "There is no action to undo"), "no further: " + nothing.text);

            //  Only the last ones are kept. What was not done takes no place.
            for (int c = 0; c < 12; c++){
                game.run(call("hold", R"({"buttons":["RIGHT"],"ms":17})"));
                game.run(call("hold", R"({"buttons":["TURBO"],"ms":17})"));
            }
            failures.check(console.state.x == 12, "12 steps");
            game.run(call("go_back", R"({"actions":3})"));
            failures.check(console.state.x == 9, "three back: " + std::to_string(console.state.x));
            game.run(call("hold", R"({"buttons":["RIGHT"],"ms":170})"));
            game.run(call("go_back"));
            failures.check(console.state.x == 9, "one back: " + std::to_string(console.state.x));
            game.run(call("go_back", R"({"actions":7})"));
            //  (An action that was refused has cost the oldest place.)
            failures.check(console.state.x == 5, "as far as it goes: " + std::to_string(console.state.x));

            //  What the player did is not undone.
            game.run(call("hold", R"({"buttons":["RIGHT"],"ms":17})"));
            game.player_played();
            failures.check(game.run(call("go_back")).is_error && console.state.x == 6, "not past the player");
            //  A place that could not be kept: nobody knows how far back the
            //  others are.
            game.run(call("hold", R"({"buttons":["RIGHT"],"ms":17})"));
            console.keeps = false;
            game.run(call("hold", R"({"buttons":["RIGHT"],"ms":17})"));
            console.keeps = true;
            failures.check(game.run(call("go_back")).is_error && console.state.x == 8, "not past a place that is missing");

            //  A short hold that shows nothing yet is not said to do nothing.
            for (int c = 0; c < 4; c++){
                const PlayResult result = game.run(call("hold", R"({"buttons":["B"],"ms":50})"));
                failures.check(holds(result.text, "the same as before") && result.text.find('\n') == result.text.rfind('\n'), "a short hold: " + result.text);
            }

            //  The memory is gone: said once.
            expert->gone = true;
            const std::string gone = "The program cannot read the game's memory now: go by the screen.";
            const PlayResult lost = game.run(call("wait", R"({"ms":17})"));
            failures.check(holds(lost.text, gone) && !holds(lost.text, "from its memory"), "without memory: " + lost.text);
            const PlayResult still_lost = game.run(call("run_right"));
            failures.check(still_lost.is_error && holds(still_lost.text, "in the middle of this") && !holds(still_lost.text, gone), "only once: " + still_lost.text);
            failures.same("no advice", game.advice(), "");
            expert->gone = false;
            failures.check(holds(game.run(call("look")).text, "The game, from its memory: x 18"), "it is back");
        }

        {
            //  The user has the pause off, and a console that cannot stand still:
            //  as on every console.
            for (int which = 0; which < 2; which++){
                console.can_stand_still = which == 0;
                options.stand_still = which == 1;
                options.go_back = false;
                AnyGame game(console, facts, options);
                console.did.clear();
                game.ai_thinks();
                const PlayResult result = game.run(call("hold", R"({"buttons":["B"],"ms":20})"));
                failures.same("without a pause", result.text, "Held B for 50 ms. Screen: the same as before the action; still now.");
                failures.same("without a pause on the console", joined(console.did), "hold B 50; wait 250; wait 200");
                failures.check(game.run(call("go_back")).is_error, "there is no such tool");
                if (which == 0){
                    failures.check(holds(game.instructions(), "goes on while the AI thinks") && !holds(game.instructions(), "stands still while"), "the race goes on");
                }
            }
        }
        return failures.result();
    }
};


}   //  namespace


void add_tests_Engine(UnitTestDatabase& database){
    database.add<Test_EngineWords>();
    database.add<Test_EngineLastAction>();
    database.add<Test_EngineStandsStill>();
}


}
}
}
