/*  AIPlaysAll AI Plays: what was tried and changed nothing
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  An AI that is stuck does the same thing again and again: A in front of
 *  something that is not a person, a walk into a wall. Each result says that
 *  the screen is as it was, but not that this was so the last three times too,
 *  and once the conversation has started over the AI does not know it at all.
 *
 *  This remembers it: which actions left which screen as it was. The third
 *  time that the same action does so (and the fifth action in a row, whatever
 *  they were) the result says it, with everything that was tried on that
 *  screen. It is remembered over the start of a new conversation, and for the
 *  screens the player comes back to.
 *
 *  Better no word than a wrong one:
 *
 *  -   A screen is the same one only when every cell of it is (ScreenSight).
 *      Where water, grass or an arrow keeps moving, mostly nothing is said.
 *
 *  -   What an action did can come late (a menu that loads). When the screen
 *      is another one at the next call, or after the next action, the actions
 *      of the last moments are not counted: nobody knows which one did it.
 *
 *  -   Of several touches between two pictures nobody knows which did what:
 *      they are not counted.
 *
 *  What it cannot see: a touch that opens something later than the look behind
 *  it, where the next touch closes that again. No picture shows it.
 *
 *  No Qt in this header: programs of the games include it.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_Tries_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_Tries_H

#include <chrono>
#include <deque>
#include <string>
#include <vector>
#include "ClaudePlays_AnyGame.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


class Tries{
public:
    using Time = std::chrono::steady_clock::time_point;

    //  The AI is told the third time that the same action changes nothing, ...
    static constexpr int SAME_ACTION = 3;
    //  ... after this many actions in a row that did not, whatever they were,
    //  and every so many after that.
    static constexpr int IN_A_ROW = 5;
    //  From here on, with a few different ones among them, that the game may
    //  not get the buttons at all.
    static constexpr int NOTHING_WORKS = 10;
    //  What a touch did can be seen this long after it: as long as is waited
    //  after a press.
    static constexpr std::chrono::milliseconds TOUCH_SHOWS{450};
    //  An action that left the screen as it was is taken back when the screen
    //  changes after all, until the screen was still the same this long after
    //  it.
    static constexpr std::chrono::milliseconds COMES_LATE{2000};

    //  In all of these, "now" is when the picture was asked for. (It can come
    //  much later: a screenshot of a phone, or the text that is read in it.)

    //  The screen in front of a call, whatever call it is. "acts": the call
    //  does something to the game (not a look or a wait). Returns what the AI
    //  is told of a touch that was done() before it, or nothing.
    std::string before(const ScreenSight& screen, bool acts, Time now = std::chrono::steady_clock::now());

    //  An action was done, "words" (action_words()). "nothing": it left the
    //  screen as it was (screen_stayed()). Returns what the AI is told, or
    //  nothing.
    std::string after(const std::string& words, bool nothing, Time now = std::chrono::steady_clock::now());

    //  An action was done without a look at the screen after it (a touch).
    //  What came of it shows in the next picture that comes late enough.
    //  "now": when it can be seen at the earliest, on a console whose picture
    //  comes late.
    void done(const std::string& words, Time now = std::chrono::steady_clock::now());
    //  From when on a picture tells what a touch did that is waited for. Long
    //  ago: there is none.
    Time shows_at() const;
    //  The screen at the end of a call. Returns what before() does.
    std::string seen(const ScreenSight& screen, Time now = std::chrono::steady_clock::now());

    //  The picture stands still because no new one comes in: what was done
    //  last cannot be judged.
    void not_seen();
    //  The screen changed (for a moment): what was done in the last moments may
    //  have done that, and is not counted.
    void take_back();

    //  What was tried on this screen, all without a change: "press {...} (3
    //  times), hold {...}". Empty: nothing.
    std::string here(const ScreenSight& screen) const;
    //  Nothing at all is remembered.
    bool empty() const{ return m_here.tries.empty() && m_left.empty(); }

private:
    struct Try{
        std::string words;
        int count = 0;
    };
    struct Place{
        ScreenSight screen;
        //  The one that was done last at the end.
        std::vector<Try> tries;
        //  How many of them since an action last did something here.
        int in_a_row = 0;

        int all() const;
        std::string list() const;
    };

    //  An action that was counted on this screen, and could still do something.
    struct Unsure{
        std::string words;
        Time at;
    };

    //  Goes to the place of this screen. When it is another one, what was done
    //  in the last moments may have done that: it is taken back.
    void go_to(const ScreenSight& screen);
    void leave();
    //  The screen is the same as ever: what was done long enough ago did
    //  nothing.
    void settle(Time now);
    //  What the touch did that is waited for.
    std::string judge(const ScreenSight& screen, Time now);

    //  The place of the screen, and the ones that were left (the oldest
    //  first). Only places where something was tried are kept.
    Place m_here;
    std::deque<Place> m_left;
    std::vector<Unsure> m_unsure;
    //  The last picture before the touches that are waited for, and these.
    ScreenSight m_seen;
    std::vector<std::string> m_done;
    Time m_done_at;
};

//  A call in words that are the same for the same action: without the picture
//  and the text that were asked for with it. "press {"buttons":["A"]}"
std::string action_words(const PlayCall& call);


}
}
}
#endif
