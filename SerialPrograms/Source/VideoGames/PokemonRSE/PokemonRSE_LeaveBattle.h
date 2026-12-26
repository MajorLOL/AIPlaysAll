/*  Leave Battle
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  How to get out of a wild battle in Ruby, Sapphire and Emerald.
 *
 *  What the game does (pret/pokeemerald and pret/pokeruby):
 *   -  A Smoke Ball and Run Away always get away.
 *   -  Shadow Tag, Arena Trap (not for a Flying type or Levitate), Magnet Pull
 *      (for a Steel type) and moves like Wrap refuse RUN before the turn
 *      starts. Speed does not help, and neither does trying again.
 *   -  Else a lead that is at least as fast gets away, and a slower one has a
 *      chance that grows with each try. After "Can't escape!" the foe moves.
 *   -  When the lead faints: "Use next POKeMON?". NO is one more try to run,
 *      which Shadow Tag and Arena Trap do not refuse; if it fails, the party
 *      stays until one is sent out.
 *   -  After a win a new move can come with two questions in a row, "Delete a
 *      move to make room?" and "Stop learning?". NO and then YES changes
 *      nothing. Two times NO asks both again, two times YES forgets a move.
 *
 *  A lost press of the D-pad at RUN opens the bag or the party instead. Nothing
 *  is done there: B goes back to the menu.
 *
 *  B closes every text of the battle, answers NO, stops an evolution, and does
 *  nothing in the battle menu or in the field: it is the button to press when
 *  it is not clear what is on the screen.
 *
 *  Experimental: not tried on a console yet.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_LeaveBattle_H
#define PokemonAutomation_PokemonRSE_LeaveBattle_H

#include "Common/Cpp/Time.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
namespace NintendoSwitch{
namespace PokemonRSE{


enum class BattleScreen{
    MENU,       //  FIGHT, BAG, POKeMON, RUN.
    ARROW,      //  A text that waits for a button.
    YES_NO,     //  The text box with YES and NO above it.
    TEXT,       //  Only the text box: a text being printed, an animation.
    PARTY,      //  The party, to send out the next one.
    BLACK,
    OTHER,      //  None of these: the field, the moves, the numbers of a new level.
};
BattleScreen read_battle_screen(const ImageViewRGB32& screen);


//  What to press next, from what is on the screen.
class LeaveBattle{
public:
    enum class Action{
        NONE,
        RUN,
        FIGHT,          //  With the first move.
        CLOSE,          //  B.
        YES,            //  A.
        NEXT_POKEMON,   //  The next one of the party.
        LEFT,           //  Done: the battle is over.
        REFUSED,        //  No getting away.
        STUCK,          //  No end in sight.
    };

    //  "fight_when_refused": only for a Pokemon that may faint.
    LeaveBattle(bool fight_when_refused)
        : m_fight(fight_when_refused)
    {}

    Action next(BattleScreen screen, WallClock now);

    int runs() const{ return m_runs; }
    int turns() const{ return m_turns; }

private:
    Action press(Action action){
        m_pressed = true;
        return action;
    }

private:
    const bool m_fight;

    bool m_started = false;
    WallClock m_start;
    BattleScreen m_screen = BattleScreen::OTHER;
    WallClock m_since;          //  How long this screen is there, or since the last button.
    WallClock m_last_battle;    //  The last time that something of the battle was there.
    WallClock m_last_black;
    bool m_black = false;       //  Black, and nothing sure of the battle after it.
    bool m_pressed = false;

    int m_runs = 0;
    int m_turns = 0;
    int m_sent_out = 0;
    int m_questions = 0;        //  In a row, without a text that waits in between.
    bool m_answered = false;
    //  Black can be more than the end: the party, an evolution.
    bool m_more_than_run = false;

    //  Since the menu was there:
    bool m_text = false;        //  A text. Without one, black is not the end of the battle.
    bool m_asked = false;       //  A question, so the party may be there to send out the next one.
    int m_closed = 0;           //  Tries to close the party.
};


}
}
}
#endif
