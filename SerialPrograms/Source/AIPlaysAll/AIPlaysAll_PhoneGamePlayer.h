/*  AIPlaysAll Phone Game: how a game on the phone is played by its words
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the programs of Arknights and Azur Lane have in common, on top of the
 *  Host of AIPlaysAll_PhoneGame.h:
 *
 *    - A game puts windows over what was asked for: a reward, a network error,
 *      a question. A list says which words a window has and what to answer
 *      (Window); look() gives the first screen that has none of them.
 *    - Nothing is ever paid: a question that costs premium currency or money is
 *      answered with no, whatever the program was doing.
 *    - A round is made of parts: one that does not work out (PartFailed) is
 *      noted and the next one starts from the home screen. What only the
 *      player can do (GameStopped) ends the program with that text.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PhoneGamePlayer_H
#define PokemonAutomation_AIPlaysAll_PhoneGamePlayer_H

#include <functional>
#include <map>
#include <optional>
#include <vector>
#include <QString>
#include <QStringList>
#include "AIPlaysAll_PhoneGame.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PhoneGame{


//  The program ends: the game wants something of its player, or shows what the program does not know.
struct GameStopped{
    QString why;
};
//  This part does not work out now: a round goes on with the next one.
struct PartFailed{
    QString why;
};


enum class Answer{
    YES,        //  the button that agrees (never when it costs something)
    NO,         //  the button that does not, or Android's back key
    TAP,        //  a tap beside what it shows
    BACK,       //  Android's back key
    WAIT,       //  it goes away by itself
    STOP,       //  the program ends, with "say"
};

//  A window that comes over what the program looks for.
struct Window{
    //  It has all of these words (they may run on over lines).
    std::vector<const char*> words;
    Answer answer = Answer::BACK;
    //  For the log; for STOP: what the player has to do.
    const char* say = "";
    //  The button to touch, when it is not one of yes_words() or no_words().
    const char* button = nullptr;
};


class Player{
public:
    Player(Host& host, std::vector<Window> windows, QStringList yes_words, QStringList no_words);
    virtual ~Player() = default;

    //  The screen as it is, once every window that the program knows is answered.
    Screen look();
    //  Looks (and answers windows) until "seen" says yes. Nothing: it did not come.
    std::optional<Screen> look_for(double seconds, const std::function<bool(const Screen&)>& seen, int every_msec = 800);
    //  Touches the first of the words that is there, then waits a moment. False: none of them is.
    bool press(const Screen& screen, const QStringList& words, const Area& area = Area(), Match match = Match::WHOLE, int wait_msec = 1200);

    //  Agrees to the question on the screen, or does not. False: its button was not found.
    virtual bool agree(const Screen& screen);
    virtual bool decline(const Screen& screen);

    //  Does what is on the screen cost premium currency or money, once it is agreed to?
    virtual bool costs_money(const Screen& screen) const = 0;

    //  A part of a round, with its name for the log. False: it failed (the log and a picture say how).
    bool part(const QString& name, const std::function<void()>& what);

protected:
    //  What to do with a window of the game that needs more than a Window can say. True: it was answered.
    virtual bool answer_own(const Screen& screen){ (void)screen; return false; }
    //  Where a tap does nothing but close what lies over the screen.
    virtual QPoint beside(const Screen& screen) const{ return screen.at(0.5, 0.93); }

    void say(const QString& text, Color color = Color());

    //  The seconds that were spent waiting for what goes away by itself (a download): no time limit should count those.
    double waited() const{ return m_waited; }
    //  How many windows with what the game gives (Answer::TAP) were touched away.
    int gifts() const{ return m_gifts; }

    Host& m_host;

private:
    bool answer(const Screen& screen);
    //  One more answer without a clear screen in between: the game may go round between a few windows.
    void count_answer(const Screen& screen);

    const std::vector<Window> m_windows;
    const QStringList m_yes;
    const QStringList m_no;
    //  How often in a row the same window was answered.
    const Window* m_last_window = nullptr;
    int m_in_a_row = 0;
    int m_answers = 0;
    bool m_waiting = false;
    double m_waited = 0;
    int m_gifts = 0;
};


//  Runs what plays the game: what only the player can do becomes the program's message.
void play_program(const std::function<void()>& what);


//  How light a part of the picture is, 0 (black) to 1 (white): the middle value of its pixels.
double lightness(const QImage& picture, const QRect& box);
//  How much more blue than red a part of the picture is, -1 to 1 (the middle value of its pixels).
double blueness(const QImage& picture, const QRect& box);


}
}
}
#endif
