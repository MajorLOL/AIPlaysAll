/*  AIPlaysAll AI Plays: the same round again and again
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  ClaudePlays_Tries.h sees an action that changes nothing. An AI also gets
 *  stuck while everything it does works: in and out of the same door, to the
 *  end of a road and back, the same menu opened and closed. Each result is
 *  fine by itself, and after the conversation has started over it does not
 *  know that it did this before.
 *
 *  Two things are seen here:
 *
 *  -   The same actions round and round, with the same screens: a round of two
 *      to six actions, three times in a row.
 *
 *  -   The player walks up to the same place for the third time ("walked": a
 *      game whose program knows that it did).
 *
 *  Only since the last time that something new came of an action (news()): a
 *  battle, a text that was not heard before. An AI that walks up and down in
 *  the grass until something jumps out of it is not stuck.
 *
 *  What the AI is told: that a list of warnings does not get a player out of a
 *  corner, and that a list of what is left to do does, is what the makers of
 *  PokeBench found (347 explainers of help for an AI that plays Emerald). So
 *  it says what was done from this place, and what was not done from it yet.
 *
 *  No Qt in this header: programs of the games include it.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_Rounds_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_Rounds_H

#include <deque>
#include <string>
#include <vector>
#include "ClaudePlays_AnyGame.h"

namespace PokemonAutomation{
class UnitTestDatabase;
namespace AIPlaysAll{
namespace ClaudePlays{


class Rounds{
public:
    //  The AI is told the third time, and then not again for as many actions as
    //  it went round until then: the sixth time, the twelfth...
    static constexpr int TOLD_AT = 3;
    static constexpr size_t LONGEST_ROUND = 6;
    //  The actions that are remembered.
    static constexpr size_t REMEMBERED = 72;

    //  Something the player can do from any place: "walk up". "in_words": the
    //  words of an action that does it hold one of these, as whole words.
    struct Option{
        std::string name;
        std::vector<std::string> in_words;
    };

    explicit Rounds(std::vector<Option> options);

    //  An action was done, with the screen before and after it. "walked": the
    //  player is at another place now. (A walk has other water and flowers
    //  around it each time: then the screens need only be alike.) Returns what
    //  the AI is told, or nothing.
    std::string acted(
        const std::string& words, bool walked,
        const ScreenSight& before, const ScreenSight& after
    );
    //  Something new came of the last action: what was done before it was no
    //  round.
    void news();
    //  The player had the controller, or nobody knows what the last action did.
    void forget();

private:
    struct Action{
        std::string words;
        bool walked = false;
        //  Not valid: a place that cannot be told from the ones next to it (on
        //  the open sea).
        ScreenSight before;
        ScreenSight after;
    };
    //  "second" is what "first" was, a round earlier.
    static bool same_action(const Action& first, const Action& second);
    //  How many times in a row the last "length" actions were done. 0: it is no
    //  round.
    int times_done(size_t length) const;
    //  How many times the player walked up to where the player is now. "since":
    //  how many actions ago that was for the first time.
    int times_here(size_t& since) const;
    //  What was done from this place, and what was not.
    std::string from_here() const;

    const std::vector<Option> m_options;
    std::deque<Action> m_actions;
    //  How many of them are from before the last news.
    size_t m_old = 0;
    //  For this many actions more the AI is not told anything.
    size_t m_quiet = 0;
};


void add_tests_Rounds(UnitTestDatabase& database);


}
}
}
#endif
