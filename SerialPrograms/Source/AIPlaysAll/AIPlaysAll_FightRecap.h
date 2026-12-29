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
    std::string caught;     //  "Zapdos"
    bool shiny = false;     //  the one caught
    size_t balls = 0;       //  thrown at it, 0: not counted
    int64_t ended = 0;      //  ms since 1970

    //  The stream wants to hear of it whenever it comes: a big one, a lost
    //  one, a catch that matters.
    bool worth_telling() const;
};


//  What a program sees during one battle. (On the program's thread.)
class FightNotes{
public:
    void start();

    //  The foe that is out ("PIKACHU"), as often as it is read. Another name,
    //  or the same one after one that fainted: the next one.
    void foe(const std::string& name);
    //  The foe that is out has fainted. Once for each: the game says so once
    //  for every Pokemon that gets experience.
    void foe_down();
    //  That text named who got the experience ("VENUSAUR"; empty: a name that
    //  is not known).
    void own(const std::string& name);
    //  A move was picked ("RAZOR LEAF", empty: its name was not read).
    void move(const std::string& name);
    //  The move picked last did not happen (no PP, DISABLE, a lost press).
    void no_move();
    void foe_hp(double share);
    void heal(){ m_fight.heals++; }
    void x_item(){ m_fight.x_items++; }
    //  "PLAYER defeated LASS JANICE!": who was beaten, as the game writes it
    //  after "after" ("defeated "). Not a whole line, or not letters only
    //  (read wrong): nothing.
    void beaten(const std::string& text, const std::string& after);

    //  What was noted, once the battle is over. "label": the story's name for
    //  it ("Lt. Surge", "Rival (Cerulean)", "Trainer 4 on Route3").
    Fight finish(End end, bool wild, const std::string& label) const;

private:
    Fight m_fight;
    std::string m_beaten;
    std::string m_last_move;
    bool m_moved = false;       //  m_last_move is counted
};


//  "We beat Lt. Surge in 8 moves! Voltorb, Pikachu and Raichu went down.
//  Venusaur did the work with Razor Leaf, 62% HP left." Plain ASCII, at most
//  "most" bytes: what matters least goes first. Empty: nothing to tell.
std::string fight_recap(const Fight& fight, size_t most = 200);


//  ---- The parts below are for the tests too. ----

//  "MR. MIME" -> "Mr. Mime", "HO-OH" -> "Ho-Oh".
std::string plain_name(const std::string& name);
//  "CeladonCity_Gym" -> "in Celadon City Gym", "Route3" -> "on Route 3".
std::string place_of_map(const std::string& map);

//  The checks of this file: empty if all is well, else a line for each that
//  failed. (Part of the commentary's: commentary_test_failures().)
std::string fight_recap_test_failures();


}
}
}
#endif
