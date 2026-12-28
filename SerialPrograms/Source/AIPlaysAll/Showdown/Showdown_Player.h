/*  AIPlaysAll Pokemon Showdown: the player of one battle
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  It gets the lines of a battle as the server sends them, keeps track of what
 *  is known, and says what to choose. It knows nothing of the connection
 *  (Showdown_Client.h), so that a test can hand it the lines of a battle.
 *
 *  How it chooses: it fills in what it cannot see of the other team (a guess
 *  from the sets that Showdown's own teams have, several times over), plays
 *  each of those battles ahead with a simulator of its own (Showdown_Battle.h
 *  and Showdown_Search.h), and takes what won most often.
 *
 *  Not thread-safe: one thread uses it. No Qt in this header.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Showdown_Player_H
#define PokemonAutomation_AIPlaysAll_Showdown_Player_H

#include <stddef.h>
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Showdown{


struct PlayerSettings{
    //  How long to think about one choice, at most.
    double seconds = 3;
    //  0: half of what the computer has.
    size_t threads = 0;
};

//  One thing that can be chosen, and what it is worth.
struct Option{
    //  For the server, without the slash: "move 1", "move 2 terastallize",
    //  "switch 3", "team 312456", "default".
    std::string choice;
    //  For the user: "Earthquake", "Earthquake, terastallized", "Switch to Pikachu".
    std::string text;
    //  0 to 1: how much of the thinking went to it (it goes to what looks good).
    double share = 0;
    //  0 to 1: how often the battle is won after it, as far as the player can tell.
    double win_chance = 0.5;
};

struct Decision{
    //  Never empty once decide() returned: the best first.
    std::vector<Option> options;
    //  Battles that were played ahead.
    size_t looked_at = 0;
    const Option& best() const{ return options.front(); }
};

struct BattleResult{
    bool ended = false;
    bool tie = false;
    //  The name of the winner; empty for a tie.
    std::string winner;
    //  This player won.
    bool won = false;
    int turns = 0;
};


class BattlePlayer{
public:
    //  "room": "battle-gen9randombattle-123": the format is in it. "log": a line
    //  for the user now and then (what it does not know); may be empty.
    BattlePlayer(std::string room, PlayerSettings settings, std::function<void(const std::string&)> log = nullptr);
    ~BattlePlayer();
    BattlePlayer(const BattlePlayer&) = delete;
    void operator=(const BattlePlayer&) = delete;

    //  Why battles of this format cannot be played, for the user ("gen9vgc2026":
    //  two Pokemon at a time). Empty: they can.
    static std::string why_not(const std::string& format);
    //  Whether the player brings a team of its own (not for the random battles).
    static bool needs_team(const std::string& format);

    //  Every line of the battle's room, in order, also the ones that are not for it
    //  (chat). It returns true when a choice is asked for now, with everything that came
    //  before it known: call decide() then.
    bool line(const std::string& line);

    //  What to choose. Takes up to the seconds of the settings. "stop" (may be null)
    //  ends the thinking early.
    Decision decide(const std::atomic<bool>* stop = nullptr);
    //  The number that the server wants back with the choice ("/choose move 1|12").
    int request_id() const;
    //  The server did not take the last choice ("|error|[Invalid choice]" or
    //  "[Unavailable choice]"): the option is not given again for this request.
    void refuse(const std::string& choice);

    //  The state of the battle as text, for an AI that helps to choose.
    std::string describe() const;

    int turn() const;
    const BattleResult& result() const;
    //  The name of the one on the other side, as far as it is known.
    std::string foe_name() const;

private:
    struct Data;
    std::unique_ptr<Data> m_data;
};



}
}
}
#endif
