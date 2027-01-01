/*  AIPlaysAll: talking through a fight, as it happens
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Experimental. MajorLOL, 29 December 2026: the commentator of the stream
 *  ("Blob") says too little. He has to say that a wild battle comes, which move
 *  is next, how much HP it cost, and how the fight went.
 *
 *  A story program tells what happens (Commentary::fight_talk()), Words makes a
 *  line of it, and Pace keeps the voice with the game: one line at a time, and
 *  what comes too late is left out. It is only heard: a card at every turn
 *  would hide the text of the game.
 *
 *  Only what the program saw is told, and the lines are the program's own: the
 *  AI is too slow for a turn, and would cost something at each.
 *
 *  No Qt in this header: programs of the games include it.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_FightTalk_H
#define PokemonAutomation_AIPlaysAll_FightTalk_H

#include <stddef.h>
#include <stdint.h>
#include <initializer_list>
#include <map>
#include <random>
#include <string>
#include "AIPlaysAll_FightRecap.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace FightTalk{


enum class Kind{
    BEGINS,     //  a battle comes up
    TURN,       //  a move is picked
    FOE_DOWN,   //  one of a trainer's fainted, and the battle goes on
    CATCHING,   //  this one is to be caught
    BALL,       //  a ball was thrown
    HEAL,       //  a healing item was used
    X_ITEM,     //  X ATTACK and the like was used
    LEFT,       //  ran away
    OVER,       //  the overview at the end
};

struct Moment{
    Kind kind = Kind::BEGINS;
    bool wild = false;
    std::string label;          //  BEGINS: the story's name for it ("Lt. Surge")
    std::string foe;            //  BEGINS, FOE_DOWN, CATCHING, LEFT: "Geodude", empty: not known
    FightRecap::Turn turn;      //  TURN
    FightRecap::Fight fight;    //  OVER
    int64_t when = 0;           //  ms since 1970 (fight_talk() fills it in)
};


//  The words for a moment, other ones each time: training is hundreds of the
//  same fights. (On one thread.)
class Words{
public:
    explicit Words(uint32_t seed);
    //  Plain ASCII, one or a few short sentences. Empty: nothing to say.
    std::string line(const Moment& moment);

private:
    //  One of the list, not one of the last ones.
    const char* pick(std::initializer_list<const char*> list);
    size_t random(size_t count);

    std::string begins(const Moment& moment);
    std::string turn(const FightRecap::Turn& turn, bool wild);
    std::string over(const FightRecap::Fight& fight);

private:
    std::mt19937 m_random;
    std::map<const char*, uint64_t> m_used;     //  a text of the lists -> when
    uint64_t m_count = 0;
};


//  Which moment is said, and when. "voice_ms": how long the voice still talks.
class Pace{
public:
    //  Newer news takes the place of what still waits.
    void add(const Moment& moment);
    bool waiting() const{ return m_waits; }
    //  The one to say now. False: none, or the voice is still busy.
    bool take(Moment& out, int64_t now, int64_t voice_ms);
    void clear(){ m_waits = false; }

    //  Said until this long after it happened.
    static int64_t fresh_ms(Kind kind);
    //  The next line may be made while the last one ends.
    static constexpr int64_t VOICE_ENDS_MS = 300;

private:
    bool m_waits = false;
    Moment m_moment;
};


//  The checks of this file: empty if all is well, else a line for each that
//  failed. (Part of the commentary's: commentary_test_failures().)
std::string fight_talk_test_failures();


}
}
}
#endif
