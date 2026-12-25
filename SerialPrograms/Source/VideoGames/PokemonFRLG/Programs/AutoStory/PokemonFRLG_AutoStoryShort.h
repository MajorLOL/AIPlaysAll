/*  FRLG AutoStory: the short story (less training)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The option "Short story" (experimental): only the lead is trained, and
 *  LAPRAS once, for the League. VOLTORB and VAPOREON are caught and carried
 *  along as always (the story needs their places in the party), but they are
 *  not trained and do not fight. The lead goes a little higher for it, and a
 *  room of the League that is lost is tried again from the save in front of
 *  it before anybody trains more.
 *
 *  The generator writes what changes into the GRIND steps (SHORT_TRAINING in
 *  SerialPrograms/Tools/FRLGStoryGen/Source/Spec_Base.cpp; the numbers are
 *  from its battle simulation). No step is added or taken away: a save
 *  fits both ways, and the option can be turned on in between. (Turned off
 *  after the League it leaves a team that is not trained: VOLTORB at 16 would
 *  fight in the League again.)
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_AutoStoryShort_H
#define PokemonAutomation_PokemonFRLG_AutoStoryShort_H

#include "PokemonFRLG_AutoStoryScript.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  What a GRIND step asks for with the options of this run.
struct StoryTraining{
    bool skip = false;      //  No training at all.
    int level = 0;          //  The level, before "Extra levels".
    bool candies = false;   //  First the Rare Candies in the bag.
};

inline StoryTraining story_training(const StoryStep& step, bool short_story, bool x_items){
    StoryTraining ret;
    ret.level = step.p0;
    ret.candies = (step.p4 & 0x100) != 0;
    if (short_story && (step.p4 & 0x200) != 0){
        ret.skip = true;
        return ret;
    }
    if (short_story && (step.p4 & 0x400) != 0){
        ret.candies = false;
    }
    //  The level of the short story comes first: the League's, where the X
    //  items are not used.
    const int short_level = (int)((step.p4 >> 24) & 0x7f);
    const int x_level = (int)((step.p4 >> 16) & 0xff);
    if (short_story && short_level > 0){
        ret.level = short_level;
    }else if (x_items && x_level > 0 && x_level < step.p0){
        ret.level = x_level;
    }
    return ret;
}


//  The starters the generator has a short story for. (The others need better
//  moves first: with the ones the story gives them, the lead and LAPRAS alone
//  win the League far less often.)
inline bool story_short_has(const StoryScript& script){
    for (size_t k = 0; k < script.step_count; k++){
        if (script.steps[k].type == StepType::GRIND && (script.steps[k].p4 & 0x200) != 0){
            return true;
        }
    }
    return false;
}


//  ELECTRODE and VAPOREON of a save that was played without the option: from
//  this level on (both of them) the team is the one of the whole story, and
//  fights as always. (team-sim --gauntlet: with the two at 47, the lead at 78
//  and LAPRAS at 54, the League is won about as often as with the plan's
//  levels.)
constexpr int STORY_SHORT_TRAINED = 45;


//  A room of the first League was lost: load the save in front of it again,
//  or let the loss stand (more training, and the League from its start)?
//  Without the short story: never again (that save has the PP the rooms
//  before it used up). With it: up to three fights from one save, since the
//  lead does nearly all of it and the fights go differently each time
//  (simulated: 77 Leagues in 100 without a loss, 88 in 100 this way). Not
//  with half of the fighters or more down as the battle began ("worn").
//  "losses": from this save, this one included.
constexpr int STORY_SHORT_ROOM_TRIES = 3;
inline bool story_short_room_again(int losses, int fighters, int were_down){
    const bool worn = fighters > 0 && (fighters - were_down) * 2 <= fighters;
    return losses < STORY_SHORT_ROOM_TRIES && !worn;
}


//  How many of a healing item the League again (chapters 13 to 15) starts
//  with: "planned" of the BUY step, "kind" its p2 (1 REVIVE, 2 FULL RESTORE
//  or MAX POTION). The short story's two fighters use the ones that restore
//  HP in the battles as well, and need more of them.
constexpr int STORY_SHORT_RESTORES = 8;
inline int story_league_kit(int planned, int kind, bool short_team){
    return short_team && kind == 2 && planned > 0 && planned < STORY_SHORT_RESTORES ? STORY_SHORT_RESTORES : planned;
}


}
}
}
#endif
