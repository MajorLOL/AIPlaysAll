/*  Pokemon FRLG AI Plays: routines for HMs, Fly, elevators and boulders
 *
 *  AIPlaysAll's own (experimental: not tested on a console yet).
 *
 *  What the AI had to do button by button, some 20 to 30 presses each time
 *  with a picture in between, as one tool each: teach an HM, use one on what
 *  is in the way, fly to a town, take an elevator, push a boulder. (On PokeRL's
 *  Discord every AI that finished Pokemon Red had such routines, and one
 *  without them got no further than five badges.) They use what the AutoStory
 *  has, but not its route: each looks at the screen for where it is, and says
 *  in words what the game said when it does not work out.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_ClaudeRoutines_H
#define PokemonAutomation_PokemonFRLG_ClaudeRoutines_H

#include <functional>
#include <optional>
#include <string>
#include <vector>
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryBattle.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


struct StoryRuntime;


//  What the routines of a session remember from one to the next.
struct ClaudeFieldState{
    //  The player surfs (a step on water is shorter than one on land).
    bool surfing = false;
    //  STRENGTH was used on this map.
    bool strength = false;
    //  No Pokemon learns a move in this session (a detour of the chat, a
    //  rescue: the team is the AutoStory's, and what it learned stays).
    bool keep_moves = false;
    //  Why the question on the screen may not be answered YES
    //  (PokemonFRLG_ClaudeRules.h). Empty: it may.
    std::function<std::string()> refusal;

    //  The player is on another map now.
    void new_map(){
        surfing = false;
        strength = false;
    }
};

struct ClaudeRoutineResult{
    std::string text;
    bool is_error = false;
    //  Something was done, also where the screen looks as it did before.
    bool worked = false;
    //  What it did on the way, where that is not simply what was asked: for the
    //  way back of a detour. Also of a routine that did not work out ("walked 1
    //  right").
    std::string did;
    //  A battle came on the way, and how it ended.
    std::optional<StoryBattleResult> battle;
};


//  The names the tools take, as the game writes them.
//  The HMs: "CUT", "FLY", "SURF", "STRENGTH", "FLASH", "ROCK SMASH",
//  "WATERFALL".
const std::vector<std::string>& claude_hm_moves();
//  ... those that are used on the spot (all but FLY).
const std::vector<std::string>& claude_field_moves();
//  The places of Kanto that FLY goes to: "Pallet Town" ... "Indigo Plateau".
const std::vector<std::string>& claude_fly_places();


//  Every routine starts and ends in the overworld, with nothing open (but for
//  a question that it did not answer: the result says so). They read the
//  game's text: English and Spanish only (story_language()), except for the
//  elevator.

//  From the TM CASE. "party_slot": 1 to 6. "forget": the move to replace if
//  the Pokemon knows four ("TAIL WHIP", or its place "1" to "4"). Empty (or
//  not allowed): they are told, and nothing is taught.
ClaudeRoutineResult claude_teach_hm(
    StoryRuntime& rt, ClaudeFieldState& state,
    const std::string& move, int party_slot, const std::string& forget
);

//  On what is next to the player in "direction": a tree, water, a boulder, a
//  rock, a waterfall. FLASH has no direction.
ClaudeRoutineResult claude_use_hm(
    StoryRuntime& rt, ClaudeFieldState& state,
    const std::string& move, DpadPosition direction
);

ClaudeRoutineResult claude_fly_to(StoryRuntime& rt, ClaudeFieldState& state, const std::string& place);

//  In an elevator, wherever the player stands: to the panel, the floor ("5F",
//  "B2F", "ROOFTOP"), the ride, and out of the door.
ClaudeRoutineResult claude_elevator(StoryRuntime& rt, ClaudeFieldState& state, const std::string& floor);

//  The boulder next to the player in "direction", "tiles" tiles on, with
//  STRENGTH first where it is not on yet. The player walks behind it.
ClaudeRoutineResult claude_push_boulder(
    StoryRuntime& rt, ClaudeFieldState& state,
    DpadPosition direction, int tiles
);


//  The checks that need no console (the self-test): empty, or what failed, a
//  line each.
std::string claude_routines_test_failures();


}
}
}
#endif
