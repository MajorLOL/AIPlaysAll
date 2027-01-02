/*  Pokemon RSE AutoStory Scenes
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  People, scenes and questions of the story: reads text boxes until
 *  the player is free again, talks to someone, heals, starts a trainer's
 *  battle.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_AutoStoryScenes_H
#define PokemonAutomation_PokemonRSE_AutoStoryScenes_H

#include <chrono>
#include <string>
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
    //  A battle that starts is the player's own, and a wild Pokemon is run away
    //  from: GEODUDE out of a smashed rock. Else it may be someone else's that
    //  the player only watches (WALLY catches RALTS).
    bool own_battle = false;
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

//  When play_scene() presses START to see if the scene is over. While a script
//  holds the player START does nothing, so it may come too early: a second
//  after the last words (or battle, or black picture) where the picture stands
//  still, and after three where it never does, as in falling ash.
class SceneClock{
public:
    SceneClock(WallClock start, Milliseconds min_time)
        : m_start(start), m_min_time(min_time), m_busy(start), m_moved(start), m_tried(start)
    {}
    //  Words, a question, a battle, or a black picture: the scene goes on.
    void busy(WallClock now){ m_busy = m_moved = now; }
    //  A picture of the map: it stands still (StillPicture), or not.
    void picture(bool still, WallClock now){ m_moved = still ? m_moved : now; }

    bool try_start(WallClock now) const;
    //  START did not open the menu. True: nothing has moved for 15 seconds, and
    //  the scene takes no longer (min_time). Someone waits for a button that is
    //  not known here.
    bool stuck(WallClock now);
    //  So long has nothing moved.
    Milliseconds still_for(WallClock now) const{
        return std::chrono::duration_cast<Milliseconds>(now - m_moved);
    }

private:
    const WallClock m_start;
    const Milliseconds m_min_time;
    WallClock m_busy;
    WallClock m_moved;
    //  When START did not open the menu for the last time.
    WallClock m_tried;
};

//  A on the one in front of the player, and through what they say.
//  "answer": YES or NO. "battle_next": it ends in a battle, which is the next
//  step; returns true if that battle was over already. "patience": they walk
//  around: A again and again where they come by, so many seconds at most,
//  until a question was answered. Any other battle (GEODUDE out of a smashed
//  rock) is fought, or run away from, on the way.
bool talk(Story& story, const char* label, const char* answer, bool battle_next, int patience = 0);

//  A battle that starts now (or has started): wait up to "longest" for it,
//  through the trainer's words.
void wait_and_fight(Story& story, const char* label, Milliseconds longest);

//  Talk to the nurse in front of the player: YES, healed.
void heal(Story& story, const char* label);

//  The starter from PROF. BIRCH's bag: the cursor starts on the middle one.
void pick_starter(Story& story);

//  MR. BRINEY's boat in Dewford Town (DewfordTown_EventScript_Briney, the same
//  in the three games). He asks "where are we bound?" with the list PETALBURG,
//  SLATEPORT, CANCEL (EXIT in Emerald), the cursor on the last line. The story
//  talks to him and presses UP and A; these two read what he says, so that a
//  press that the game did not get is not noticed in another town.
//  Before the UP: until he asks.
void wait_for_boat_list(Story& story);
//  After the A: until he says "SLATEPORT, is it?". After CANCEL he is asked
//  again.
void wait_for_boat_to_slateport(Story& story);

//  Wait until the moving truck has stopped, then out of its door.
void leave_truck(Story& story);


}
}
}
#endif
