/*  Pokemon RSE AutoStory Scenes
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  People, scenes and questions of the Emerald story: reads text boxes until
 *  the player is free again, talks to someone, heals, starts a trainer's
 *  battle.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_AutoStoryScenes_H
#define PokemonAutomation_PokemonRSE_AutoStoryScenes_H

#include "PokemonRSE_AutoStoryRuntime.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


struct SceneOptions{
    //  The scene takes at least about this long (only used when the start menu
    //  is not seen to open, see play_scene()), and at most that long.
    Milliseconds min_time = std::chrono::milliseconds(1000);
    Milliseconds max_time = std::chrono::milliseconds(60000);
    //  The answers to YES/NO questions in order ("NO,YES"), the last one for
    //  the rest; empty: NO (B).
    std::string answers;
    //  Return when a battle starts, instead of fighting it.
    bool stop_at_battle = false;
    //  The wall clock, a picture that waits for buttons: A sets the time it
    //  shows, then "Is this the correct time?", which starts on NO.
    bool wall_clock = false;
    //  Return when a script opens the start menu (the POKeNAV's tutorial): the
    //  next step presses its buttons.
    bool stop_at_menu = false;
};
struct SceneResult{
    bool ended = false;     //  In time.
    bool words = false;     //  There was a text box.
    bool battle = false;    //  A battle started (stop_at_battle: it is up now).
    int answered = 0;       //  Questions.
};

//  Text boxes and questions until the player is free again: no text box, a
//  still picture, and START opens the menu. (A still picture alone does not
//  tell: someone who walks away changes too little of it, and people who walk
//  around after the scene do the same.) A battle in the scene is fought.
SceneResult play_scene(Story& story, const std::string& what, const SceneOptions& options);

//  A on the one in front of the player, and through what they say.
//  "answer": YES or NO. "battle_next": it ends in a battle, which is the next
//  step; returns true if that battle was over already. "patience": they walk
//  around: A again and again where they come by, so many seconds at most,
//  until a question was answered.
bool talk(Story& story, const char* label, const char* answer, bool battle_next, int patience = 0);

//  A battle that starts now (or has started): wait up to "longest" for it,
//  through the trainer's words.
void wait_and_fight(Story& story, const char* label, Milliseconds longest);

//  Talk to the nurse in front of the player: YES, healed.
void heal(Story& story, const char* label);

//  The starter from PROF. BIRCH's bag: the cursor starts on the middle one.
void pick_starter(Story& story);

//  Wait until the moving truck has stopped, then out of its door.
void leave_truck(Story& story);


}
}
}
#endif
