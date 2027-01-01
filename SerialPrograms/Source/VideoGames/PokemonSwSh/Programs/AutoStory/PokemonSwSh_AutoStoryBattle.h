/*  PokemonSwSh AutoStory: a battle in which the program chooses each move
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Experimental: never played on a console. So it only fights: whenever the screen
 *  shows something else, or nothing that it knows for long, it gives the game back
 *  to mash_story(), which goes on with pressing.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryBattle_H
#define PokemonAutomation_PokemonSwSh_AutoStoryBattle_H

#include <stddef.h>
#include "PokemonSwSh_AutoStoryBackend.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  Who won a battle, from what shows after its last menu: whose HP bar was empty,
//  the prize, and what the game says to the loser. The last battle menu shows in
//  every battle that goes on, so all of it starts over there.
class StoryBattleSigns{
public:
    bool in_battle() const{
        return m_in_battle;
    }
    void on_menu(){
        *this = StoryBattleSigns();
        m_in_battle = true;
    }
    //  "view": of the same moment.
    void on_look(SwShStoryBackend& backend, const StoryScreen& screen, const BattleView& view);
    //  Their HP bar was empty.
    bool own_fainted() const{
        return m_own_empty > 0;
    }
    bool foe_fainted() const{
        return m_opponent_empty > 0;
    }
    //  The battle is over, and a Pokemon can evolve.
    bool dark() const{
        return m_dark;
    }
    //  A fade that showed between two looks.
    void on_fade(){
        m_dark = true;
    }
    StoryBattleEnd end() const;

private:
    bool m_in_battle = false;
    bool m_dark = false;
    bool m_talk = false;
    bool m_lost = false;
    bool m_prize = false;
    size_t m_own_empty = 0;
    size_t m_opponent_empty = 0;
    size_t m_texts = 0;
};


//  Presses the answer to the question that shows. False: the same one still shows, so
//  it needs the same answer again. In English the words tell which one it is.
bool press_story_answer(SwShStoryBackend& backend, Button button);


//  The answers to what a battle asks: no to a new move that takes the place of
//  another, no to a change of the Pokemon, and yes to the next one after a faint.
//  Only the English words are known. In the other languages it goes by the order.
class StoryBattleAnswers{
public:
    void on_menu(){
        *this = StoryBattleAnswers();
    }
    //  A or B for the question that shows. Once for each: the next call is for the
    //  next question.
    Button answer(SwShStoryBackend& backend, const StoryBattleSigns& signs);
    //  Goes on with a text of the battle: "button", or B. The question about a new move
    //  comes up by itself after its text, so an A for that text can come too late and
    //  give up an old move.
    void press_text(SwShStoryBackend& backend, const StoryBattleSigns& signs, Button button, Milliseconds release);
    //  B left the list of the old moves, which a wrong answer led to. Nobody knows which
    //  question comes next: each time it takes the other one.
    void on_left_list(){
        m_asked = ++m_lists % 2;
    }
    //  Since the last battle menu.
    size_t asked() const{
        return m_asked;
    }
private:
    size_t m_asked = 0;
    size_t m_lists = 0;
    //  Texts after a faint of theirs.
    size_t m_texts = 0;
};


//  Why the game is given back.
enum class StoryBattleStop{
    //  The battle is over, or something shows that is no part of the fight.
    NO_BATTLE,
    //  For long nothing that is known, or nothing that goes on.
    LOST_TRACK,
    DOUBLE_BATTLE,
    //  "deadline" has passed.
    NO_TIME,
};

//  From a battle menu on. Reads who fights, and takes the move with the most damage to
//  expect. It Dynamaxes when the last one of either side stands on the field, or at
//  once if the backend's battle plan says so. No Pokemon learns a new move.
StoryBattleStop play_story_battle(SwShStoryBackend& backend, StoryBattleSigns& signs, WallClock deadline);



}
}
}
#endif
