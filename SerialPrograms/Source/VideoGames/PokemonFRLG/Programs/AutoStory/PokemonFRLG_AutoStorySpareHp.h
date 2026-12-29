/*  FRLG AutoStory: saving HP on the way to a battle
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The option "Wild battles on the way" is on "Fight" for the experience. A
 *  wild battle costs HP too, and there are ways with a trainer at the end and
 *  no Pokemon Center in between. On those the program runs from the wild
 *  battles all the same (up to the next Pokemon Center):
 *
 *  1.  Mt. Moon with BULBASAUR or SQUIRTLE, trained for BROCK to level 12 only
 *      (CHARMANDER: 18). A tester's IVYSAUR came in at level 16 with all its
 *      HP, fought 10 to 17 wild Pokemon, and stood in front of the Team Rocket
 *      Grunt next to the fossils with 8%, 15% and 19% of it: three losses, and
 *      the program stopped (26 December 2026, build 0.3.23.2). Simulated with
 *      the game's own numbers, few tries get through with the wild battles, and
 *      58 of 100 without them (WARTORTLE: 62). What it took for the rest of the
 *      way, past Super Nerd Miguel: PokemonFRLG_AutoStoryRefusedMove.h. The
 *      experience is made up for right after it: the training on Route 4 goes
 *      to a level, not to a number of battles.
 *
 *  2.  Viridian Forest with the same two, trained to level 8 only (CHARMANDER:
 *      9, with EMBER). No Pokemon Center before the Bug Catcher at the end, whose
 *      WEEDLE of level 9 poisons, and the poison goes on up to the next one. A
 *      SQUIRTLE that fought three CATERPIE on the way lost to it (29 December
 *      2026, the game itself in the emulator). Simulated, of 100 tries
 *      SQUIRTLE fails in 70 with the wild battles and in 44 without, BULBASAUR
 *      in 8 and in less than 1. (SQUIRTLE also buys two POTIONs and an ANTIDOTE
 *      for it, and then fails in less than 1.) The training for BROCK right
 *      after it goes to a level as well.
 *
 *  3.  After a lost battle, from the save before it up to that battle. The
 *      reset brings the same team back to the same way, and the same wild
 *      battles would wear it out again.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_AutoStorySpareHp_H
#define PokemonAutomation_PokemonFRLG_AutoStorySpareHp_H

#include <string>
#include "PokemonFRLG_AutoStoryScript.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  Is this step on a way where the lead needs its HP for the trainers further
//  on in the segment? "starter": "BULBASAUR"...
inline bool story_hard_way(
    const StoryScript& script, const StorySegment& segment, size_t step, const std::string& starter
){
    const std::string id = segment.id;
    if (starter == "CHARMANDER" || (id != "C1_03_VIRIDIAN_FOREST" && id != "C2_02_MT_MOON")){
        return false;
    }
    for (size_t k = step; k < segment.step_count; k++){
        const StoryStep& later = script.step(segment, k);
        if (later.type == StepType::BATTLE && later.p1 == 0){
            return true;
        }
    }
    return false;
}


//  The battle that was lost: the segment (its index) and the step.
class StoryLostBattle{
public:
    //  The one further on counts: a loss before it, on a later try, does not
    //  make the way to it any easier.
    void lost(size_t segment, size_t step){
        if (!m_known || segment > m_segment || (segment == m_segment && step > m_step)){
            m_known = true;
            m_segment = segment;
            m_step = step;
        }
    }
    //  At the start of a step: is the battle still ahead (or this step)? Once
    //  it is won and the story is past it, it is forgotten.
    bool ahead(size_t segment, size_t step){
        if (m_known && (segment > m_segment || (segment == m_segment && step > m_step))){
            m_known = false;
        }
        return m_known;
    }

private:
    bool m_known = false;
    size_t m_segment = 0;
    size_t m_step = 0;
};


}
}
}
#endif
