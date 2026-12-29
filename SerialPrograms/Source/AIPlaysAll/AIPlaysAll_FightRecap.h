/*  AIPlaysAll: the last fight, in a few words
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Experimental. MajorLOL, 29 December 2026: the commentator of the stream
 *  ("Blob") gives an overview of the last fight: who fought whom, how it went
 *  and how it ended.
 *
 *  A story program notes what it sees in a battle (FightNotes) and hands the
 *  Fight to Commentary::fight_over(); fight_recap() makes the text of it.
 *  Only what the program saw goes in: what it could not read is left out.
 *  The text is the program's own, not the AI's: it has to be exact, and it
 *  costs nothing.
 *
 *  No Qt in this header: programs of the games include it.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_FightRecap_H
#define PokemonAutomation_AIPlaysAll_FightRecap_H

#include <stddef.h>
#include <stdint.h>
#include <map>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace FightRecap{


enum class End{
    NONE,       //  no fight to tell about (ran away, no battle after all)
    WON,
    LOST,
    CAUGHT,
};

struct Foe{
    std::string name;       //  "Pikachu"
    bool down = false;      //  seen that it fainted
};

struct Fight{
    End end = End::NONE;
    bool wild = false;
    //  A gym leader, the rival, the Elite Four, a legendary Pokemon...
    bool big = false;
    std::string who;        //  "Lt. Surge", "the rival", "Lass Janice"; empty: "a trainer"
    std::string place;      //  "on Route 3" (may be empty)
    std::vector<Foe> foes;  //  in the order they were met
    //  Of the player's: how often each got experience for a foe.
    std::map<std::string, size_t> own;
    //  ... and one whose name is not known (a nickname): then nobody is named.
    bool own_unknown = false;
    //  The moves that were picked, and how often.
    std::map<std::string, size_t> moves;
    size_t turns = 0;       //  moves picked, also those without a name
    size_t heals = 0;       //  healing items used
    size_t x_items = 0;     //  X ATTACK and the like
    size_t own_down = 0;    //  the player's Pokemon that fainted
    double hp = -1;         //  the HP bar of the one that was out, last seen: 0 to 1
    double foe_hp = -1;     //  the same of the foe
    //  How much of its HP bar the player's Pokemon lost: 0 to 1. -1: not known,
    //  or not of one Pokemon alone (another one came in, an item healed it).
    double lost = -1;
    std::string caught;     //  "Zapdos"
    bool shiny = false;     //  the one caught
    size_t balls = 0;       //  thrown at it, 0: not counted
    int64_t ended = 0;      //  ms since 1970

    //  The stream wants to hear of it whenever it comes: a big one, a lost
    //  one, a catch that matters.
    bool worth_telling() const;
};


//  A move is picked: what the one before it did, and what is next. For the
//  commentator who talks through the fight (AIPlaysAll_FightTalk.h).
struct Turn{
    std::string foe;            //  "Geodude", empty: not known
    bool new_foe = false;       //  the first move against it
    size_t foe_number = 0;      //  the how manyth of this fight it is, from 1
    std::string move;           //  "Surf", empty: its name was not read
    bool same_move = false;     //  as the time before
    bool first = false;         //  the first move of the fight
    //  The move before this one, if it was against this foe. The HP bars when
    //  it was picked, and now: 0 to 1, -1: not known.
    std::string last_move;
    double foe_before = -1;
    double foe_now = -1;
    double own_before = -1;
    double own_now = -1;
};


//  What a program sees during one battle. (On the program's thread.)
class FightNotes{
public:
    void start();

    //  The foe that is out ("PIKACHU"), as often as it is read. Another name,
    //  or the same one after one that fainted: the next one.
    void foe(const std::string& name);
    //  The foe that is out has fainted. The game says so once for every Pokemon
    //  that gets experience: true the first time only.
    bool foe_down();
    //  Its name, empty: not known.
    std::string foe_out() const{ return m_fight.foes.empty() ? std::string() : m_fight.foes.back().name; }
    //  That text named who got the experience ("VENUSAUR"; empty: a name that
    //  is not known).
    void own(const std::string& name);
    //  A move was picked ("RAZOR LEAF", empty: its name was not read).
    void move(const std::string& name);
    //  The move picked last seems not to have happened (no PP, DISABLE, a lost
    //  press): the list of moves is open once more. It did happen after all if
    //  an HP bar went down since, or another foe is out: the press that ended
    //  the text can open the list too.
    void no_move();
    //  The foe's HP bar as it is now, -1: it was not read.
    void foe_hp(double share);
    //  The HP bar of the player's Pokemon. "menu": the battle menu or the list
    //  of moves is open, the bar does not move and it is the one of who is out.
    //  Until that was so once, what is read elsewhere does not count.
    void own_hp(double share, bool menu);
    //  Another one of the player's came in: its bar says nothing about the last.
    void own_changed();
    //  Fight::lost.
    double lost() const;
    void heal(){ m_fight.heals++; own_changed(); }
    void x_item(){ m_fight.x_items++; }
    //  "PLAYER defeated LASS JANICE!": who was beaten, as the game writes it
    //  after "after" ("defeated "). Not a whole line, or not letters only
    //  (read wrong): nothing.
    void beaten(const std::string& text, const std::string& after);

    //  The move picked last, with what happened since the one before.
    const Turn& turn() const{ return m_turn; }

    //  What was noted, once the battle is over. "label": the story's name for
    //  it ("Lt. Surge", "Rival (Cerulean)", "Trainer 4 on Route3").
    Fight finish(End end, bool wild, const std::string& label) const;

private:
    //  Takes m_last_move off "fight".
    void take_back(Fight& fight) const;

private:
    Fight m_fight;
    std::string m_beaten;
    std::string m_last_move;
    bool m_moved = false;       //  m_last_move is counted
    bool m_doubt = false;       //  ... but it may not have happened

    Turn m_turn;
    bool m_foe_new = false;     //  another foe since the last move
    bool m_foe_read = false;    //  its name was read since the last move
    double m_foe_now = -1;
    double m_foe_picked = -1;   //  its HP when the last move was picked
    double m_own_now = -1;
    double m_own_picked = -1;
    bool m_own_read = false;    //  in a menu, since the last move
    double m_own_start = -1;    //  of the one that is out: when it was first seen
    size_t m_own_count = 0;     //  how many bars that is, a healed one is another
};


//  "We beat Lt. Surge in 8 moves! Voltorb, Pikachu and Raichu went down.
//  Venusaur did the work with Razor Leaf, 62% HP left." Plain ASCII, at most
//  "most" bytes: what matters least goes first. Empty: nothing to tell.
std::string fight_recap(const Fight& fight, size_t most = 200);


//  ---- The parts below are for the tests too. ----

//  "MR. MIME" -> "Mr. Mime", "HO-OH" -> "Ho-Oh".
std::string plain_name(const std::string& name);
//  "Ekans" -> "an Ekans", "Zapdos" -> "Zapdos".
std::string with_article(const std::string& name);
//  "Lt. Surge", "Rival (Cerulean)": the name of a big fight as the viewers read
//  it ("the rival"), empty for any other label.
std::string big_name(const std::string& label);
//  0.62 -> "62%".
std::string percent(double share);
//  "CeladonCity_Gym" -> "in Celadon City Gym", "Route3" -> "on Route 3".
std::string place_of_map(const std::string& map);

//  The checks of this file: empty if all is well, else a line for each that
//  failed. (Part of the commentary's: commentary_test_failures().)
std::string fight_recap_test_failures();


}
}
}
#endif
