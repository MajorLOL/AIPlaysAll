/*  AIPlaysAll AI Plays: playing along with the AI
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Three things that a program with AI Plays has besides the game, the same for
 *  every game (experimental: not tried with a real AI and a real game yet):
 *
 *    - Orders: the player tells the AI something while it plays, in the field
 *      "Tell the AI something" on the page. It reaches the AI with the result of
 *      its next action, as "The player says: ...".
 *    - Aloud: for a player who sees little or nothing, a voice of the computer
 *      (AIPlaysAll_Speaker.h) says what the AI says, and the AI gets the tools
 *      tell_player and wait_for_player.
 *    - Viewers: the chat of a Twitch stream votes on a wish now and then, with
 *      the vote, the filters and the overlay of the detours (AIPlaysAll_Twitch.h).
 *      The winner reaches the AI as a wish of strangers, not as an order.
 *
 *  PlayerSide goes between a session (ClaudePlays_Engine.h) and its program: it
 *  is the Host and the Game of the session, and passes everything on to the
 *  program's own. PlayerSession is that with the page's options, the voice and
 *  the chat; a program needs only the options (PlayerOptions) and that.
 *
 *  The widget of the field is ClaudePlays_OrdersWidget.h. No Qt in this header:
 *  programs of the games include it.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_Orders_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_Orders_H

#include <stddef.h>
#include <stdint.h>
#include <chrono>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/ConfigOption.h"
#include "Common/Cpp/UiWrapper.h"
#include "AIPlaysAll/AIPlaysAll_Twitch.h"
#include "ClaudePlays_Engine.h"

namespace PokemonAutomation{

class Logger;

namespace AIPlaysAll{

class Voice;

namespace ClaudePlays{


//  What somebody told the AI.
struct Order{
    std::string text;
    //  "The player".
    std::string by;
    std::chrono::steady_clock::time_point when;
};

//  What the AI still has to be told. Any thread.
class OrderBook{
public:
    static constexpr size_t MOST_CHARACTERS = 500;
    static constexpr size_t MOST_WAITING = 8;

    enum class Given{
        YES,
        EMPTY,
        TOO_MANY,       //  The AI has not had the ones before yet.
    };
    //  On one line, and cut at MOST_CHARACTERS.
    Given give(const std::string& text, const std::string& by = "The player");
    //  All that wait, the oldest first: they are given to the AI now.
    std::vector<Order> take();
    size_t waiting() const;

    //  An AI plays from now on, and no longer. What waits then is thrown away:
    //  it was about that game. (What was written before a start stays.)
    void session_begins();
    void session_ends();
    //  The AI waits for an answer to this. Empty: no longer.
    void asks(const std::string& question);

    //  For the page.
    struct State{
        bool playing = false;
        size_t waiting = 0;
        //  The last one that the AI had, in this session.
        std::string last;
        //  The last session ended before the AI had these.
        size_t lost = 0;
        std::string question;
    };
    State state() const;

private:
    mutable std::mutex m_lock;
    std::deque<Order> m_orders;
    State m_state;
};
//  The one of the program: one AI plays at a time, and the options next to the
//  list of programs are not those of the program that runs.
OrderBook& player_orders();

//  "The player says: "go left"", a line each. "now": an old one says how old.
std::string orders_text(const std::vector<Order>& orders, std::chrono::steady_clock::time_point now);


//  Where the vote of the viewers comes from: Twitch::Stream, or in a test
//  something made up.
class VoteSource{
public:
    virtual ~VoteSource() = default;
    //  The winner of a vote that waits, if one does.
    virtual std::optional<Twitch::Choice> waiting() const = 0;
    //  The AI has it now. Returns for how long, in ms.
    virtual int64_t begin() = 0;
    virtual int64_t remaining_ms() const = 0;
    //  A moderator took it back.
    virtual bool stop_asked() const = 0;
    //  It is over: "note" goes to the chat, "usd" is what it cost.
    virtual void end(bool reached, bool timed_out, bool stopped, const std::string& note, double usd) = 0;
    //  The winner is not given to the AI at all: "note" says why.
    virtual void refuse(const std::string& note) = 0;
    //  What the AI said, for the overlay.
    virtual void thought(const std::string& text) = 0;
};

//  The wish of the viewers that the AI has now, from the vote that it won to its
//  end.
class ViewerWishes{
public:
    explicit ViewerWishes(VoteSource& source) : m_source(source){}
    //  What the AI has to hear now: a new wish, or that one is over. Empty:
    //  nothing.
    std::string word();
    //  The AI is done with it (the tool "viewers_wish_done").
    PlayResult done(bool reached);
    //  The session ends in the middle of one.
    void session_ends();
    void thought(const std::string& text);
    void cost(double usd){ m_usd = usd; }
    bool active() const{ return m_active; }

private:
    void end(bool reached, bool timed_out, bool stopped, const std::string& note);

private:
    VoteSource& m_source;
    bool m_active = false;
    double m_usd = 0;
    double m_usd_before = 0;
};
//  What the AI is told of a wish. Short: it has to fit in what a conversation
//  that starts over keeps of it.
std::string wish_text(const std::string& idea, int64_t limit_ms);


//  Between a session and its program.
class PlayerSide{
public:
    struct Parts{
        OrderBook* orders = nullptr;
        Voice* voice = nullptr;         //  null: not aloud
        VoteSource* votes = nullptr;    //  null: no vote
        //  Another AI program plays: what it says in its own conversation is not
        //  heard here, and a call may not take long.
        bool external = false;
    };
    PlayerSide(Host& host, Game& game, const Parts& parts);
    ~PlayerSide();
    PlayerSide(const PlayerSide&) = delete;
    void operator=(const PlayerSide&) = delete;

    Host& host();
    Game& game();

    //  How long wait_for_player waits for an answer.
    static constexpr std::chrono::milliseconds LONGEST_WAIT = std::chrono::minutes(4);
    static constexpr std::chrono::milliseconds LONGEST_WAIT_EXTERNAL = std::chrono::seconds(40);

private:
    class SideHost;
    class SideGame;
    OrderBook* m_orders = nullptr;
    std::unique_ptr<ViewerWishes> m_wishes;
    std::unique_ptr<SideHost> m_host;
    std::unique_ptr<SideGame> m_game;
};


//  The field "Tell the AI something" on the page.
class OrdersOption : public UiState<OrdersOption, ConfigOption>{
public:
    //  "aloud": the page says so when that is on and the computer has no voice.
    explicit OrdersOption(const BooleanCheckBoxCell& aloud);

    //  What the button and Enter do. "text": the field.
    OrderBook::Given give(const std::string& text);
    //  How it stands, for the user, in the language of the program.
    std::string status() const;
    //  Something that is wrong. Empty: nothing.
    std::string warning() const;

private:
    const BooleanCheckBoxCell& m_aloud;
};

//  The options of the page. The program adds the three to its own.
struct PlayerOptions{
    PlayerOptions();

    BooleanCheckBoxOption ALOUD;
    BooleanCheckBoxOption VIEWERS;
    OrdersOption ORDERS;
};


//  PlayerSide with what the page's options ask for, for the length of a session.
class PlayerSession{
public:
    //  "title": what the overlay of the stream calls it ("Tetris: AI Plays").
    //  "external": another AI program plays. Throws as "scope" does once the
    //  program is stopped.
    PlayerSession(
        Logger& logger, CancellableScope& scope, Host& host, Game& game,
        const PlayerOptions& options, const std::string& title, bool external
    );
    ~PlayerSession();

    Host& host(){ return m_side->host(); }
    Game& game(){ return m_side->game(); }
    //  Viewers have a say in what the AI is asked: PlaySession::Setup::viewers.
    bool viewers() const{ return (bool)m_votes; }
    //  Says how it ended, if that is on, and waits until it is said.
    void ended(CancellableScope& scope, const Ending& ending);

private:
    std::unique_ptr<Voice> m_voice;
    std::unique_ptr<VoteSource> m_votes;
    std::unique_ptr<PlayerSide> m_side;
};


void add_tests_Orders(UnitTestDatabase& database);



}
}
}
#endif
