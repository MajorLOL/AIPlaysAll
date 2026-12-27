/*  FRLG AutoStory: moves the game does not let the Pokemon use, and LEECH SEED
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  A picked move that the game refuses brings the move list back, without a
 *  turn going by. Without PP it stays that way until the next heal (the
 *  program sees that before it picks: the PP are red). The foe's DISABLE
 *  refuses a move that has PP, for the next one to four turns.
 *
 *  Until build 0.3.23.9 both were "out of PP" until the next heal. A tester's
 *  IVYSAUR lost to Super Nerd Miguel in Mt. Moon that way, three times in a
 *  row (27 December 2026): his GRIMER disabled TACKLE, the program left it out
 *  for the rest of the battle, used VINE WHIP (half damage on his three POISON
 *  Pokemon) until its PP were gone, and then GROWL. Simulated with the game's
 *  own numbers, 3000 times each, an IVYSAUR of level 16 gets past him in 58 of
 *  100 tries that way, in 76 with the move used again once it is free, and in
 *  99 with LEECH SEED on top. (WARTORTLE: 62, 68, and 96 with three POTIONs.)
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_AutoStoryRefusedMove_H
#define PokemonAutomation_PokemonFRLG_AutoStoryRefusedMove_H

#include <cmath>
#include <cstdint>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  The moves the game refused although their PP were not red.
class StoryRefusedMoves{
public:
    //  Left out for this many turns, then tried again. (DISABLE: one to four
    //  turns. A try too early costs some seconds, not a turn.)
    static constexpr int TURNS = 2;
    //  Refused this often in a row without the text of DISABLE read: no PP.
    //  (DISABLE at its longest refuses twice, two turns apart.)
    static constexpr int TRIES = 3;

    //  Another battle, or another Pokemon of the player's is out: DISABLE is
    //  over.
    void battle_over(){
        for (int& turns : m_turns){
            turns = 0;
        }
    }
    //  Healed, or another Pokemon's moves in the slots.
    void reset(){
        battle_over();
        for (int& refused : m_refused){
            refused = 0;
        }
    }

    //  The move in this slot was refused. "disabled": the game said that it
    //  is DISABLE. "used": how often it was picked since the last heal, "pp":
    //  its full PP (0: not known). True: it has no PP left.
    bool refuse(int slot, bool disabled, int used, int pp){
        if (slot < 0 || slot >= 4){
            return false;
        }
        m_turns[slot] = TURNS;
        if (disabled){
            m_refused[slot] = 0;
            return false;
        }
        m_refused[slot]++;
        if (m_refused[slot] < TRIES && (pp <= 0 || used < pp)){
            return false;
        }
        m_turns[slot] = 0;
        m_refused[slot] = 0;
        return true;
    }
    //  A turn went by, with the move in this slot.
    void turn(int slot){
        for (int& turns : m_turns){
            turns -= turns > 0 ? 1 : 0;
        }
        new_move(slot);
    }
    //  Nothing is known against the move in this slot (any more).
    void new_move(int slot){
        if (slot >= 0 && slot < 4){
            m_turns[slot] = 0;
            m_refused[slot] = 0;
        }
    }

    //  The slots to leave out (bit mask).
    uint8_t left_out() const{
        return slots_from(1);
    }
    //  Of those the ones refused in this very turn: they are refused again,
    //  whatever else is left. (The others are worth a try where nothing else
    //  does damage.)
    uint8_t refused_now() const{
        return slots_from(TURNS);
    }

private:
    uint8_t slots_from(int turns) const{
        uint8_t mask = 0;
        for (int i = 0; i < 4; i++){
            mask |= (uint8_t)(m_turns[i] >= turns ? 1 << i : 0);
        }
        return mask;
    }

    int m_turns[4] = {0, 0, 0, 0};
    int m_refused[4] = {0, 0, 0, 0};
};


//  Is LEECH SEED worth its turn? It takes an eighth of the foe's HP at the end
//  of every turn, this one included (and gives it to the player's Pokemon).
//  "foe_hp": what the foe has left, "hit": what the best attack takes on
//  average (its misses included), both as a share of the foe's full HP. Only
//  where the foe is down at least one turn sooner with it: with as many turns
//  either way it cost battles (the rival on the S.S. Anne: 78 won of 100, 95
//  without it).
inline bool leech_seed_saves_a_turn(double foe_hp, double hit){
    if (foe_hp <= 0 || hit <= 0){
        return false;
    }
    const double SEED = 1.0 / 8;
    const double without = std::ceil(foe_hp / hit - 1e-9);
    const double with = 1 + (foe_hp > SEED ? std::ceil((foe_hp - SEED) / (hit + SEED) - 1e-9) : 0);
    return with < without;
}


}
}
}
#endif
