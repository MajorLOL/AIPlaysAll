/*  FRLG AutoStory: Squirtle's Cut helper behind the team
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Blastoise does not learn CUT, so SQUIRTLE's story carries an ODDISH (or a
 *  BELLSPROUT) along for the small trees, in the party's second place: a team of
 *  six. Nothing of the PC's boxes had room next to it. In the collection (chapter
 *  20) everything that is trained, traded, evolved with a stone or hatched needs
 *  the party's sixth place: with Squirtle 52 species were left out for that (the
 *  whole story played in the built-in mGBA, 2 January 2027: 118 species, 170 with
 *  Bulbasaur).
 *
 *  So from chapter 20 on the Cut helper moves behind the team, to the sixth place,
 *  and the team is five, each in the same place as Bulbasaur's (the starter,
 *  VOLTORB, EEVEE, LAPRAS, ZAPDOS). The helper then makes room as Bulbasaur's sixth
 *  one does: it waits in the cell of the Pokemon that came out, and is back in the
 *  party before the game goes on to the next part, so the small trees are no matter.
 *  One trip needs both at a time: to MR. MIME's trader there is a tree on the way,
 *  and FLAREON waits in the box there (STORY_HELPER_STANDS_IN).
 *
 *  The steps of the story name the places of the team as it was caught.
 *
 *  Pure, for the test.
 *
 */
#ifndef PokemonAutomation_PokemonFRLG_AutoStoryCutHelper_H
#define PokemonAutomation_PokemonFRLG_AutoStoryCutHelper_H

#include <set>
#include <string>
#include <vector>
#include "PokemonFRLG_AutoStoryBattle.h"
#include "PokemonFRLG_AutoStoryScript.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  From this chapter on the helper is behind the team.
constexpr int STORY_HELPER_LAST_FROM = 20;
//  The party place of the team's member that waits in the box while the Pokemon to
//  trade and the helper are both in the party (FLAREON: it has no field move).
constexpr int STORY_HELPER_STANDS_IN = 3;

//  Is this member of the team the Cut helper?
inline bool story_is_cut_helper(const StoryTeamMember& member){
    return member.line.count("oddish") != 0;
}

//  Does this team have one that is in the way of the boxes?
inline bool story_has_cut_helper(const std::vector<StoryTeamMember>& team){
    return team.size() == 6 && story_is_cut_helper(team[1]);
}

//  The team without it (it is the party's sixth one then, and not of the team).
inline std::vector<StoryTeamMember> story_team_without_helper(std::vector<StoryTeamMember> team){
    if (story_has_cut_helper(team)){
        team.erase(team.begin() + 1);
    }
    return team;
}

//  Where the one is now that a step names by its party place (1 to 6).
inline int story_slot_helper_last(int slot){
    return slot == 2 ? 6 : slot > 2 && slot <= 6 ? slot - 1 : slot;
}

//  Is there a small tree on the way of the Pokemon that came out of a box with step
//  "out" (BOX_OUT), before it goes back in (BOX_IN)?
inline bool story_cuts_with_box_out(const StoryScript& script, const StorySegment& segment, size_t out){
    for (size_t k = out + 1; k < segment.step_count; k++){
        const StoryStep& step = script.step(segment, k);
        if (step.type == StepType::BOX_IN){
            return false;
        }
        if (step.type == StepType::TALK_YES && std::string(step.label) == "Cut tree"){
            return true;
        }
    }
    return false;
}


}
}
}
#endif
