/*  Pokemon LGPE AutoStory: what the story is made of
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  PokemonLGPE_AutoStoryData.h has the story in these types. The generator
 *  (SerialPrograms/Tools/LGPEStoryGen) writes it.
 *
 */

#ifndef PokemonAutomation_PokemonLGPE_AutoStoryScript_H
#define PokemonAutomation_PokemonLGPE_AutoStoryScript_H

#include <stddef.h>
#include <stdint.h>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLGPE{


//  A place of a walk: hundredths of a tile to the right and up, seen from the
//  first place, and the ground around it (GroundView::from_text()).
struct WalkPlaceData{
    int16_t x;
    int16_t y;
    const char* view;
    //  From here to the next place the floor moves the player: an arrow on it.
    bool slide = false;
};
struct WalkData{
    const char* name;
    const WalkPlaceData* places;
    size_t count;
};


//  How a walk ends.
enum class WalkEnd{
    //  Next to its last place.
    STAND,
    //  Through a door, a gate or stairs: on past the last place, until the
    //  screen goes dark.
    DOOR,
    //  Next to its last place, and then A to somebody or something there.
    TALK,
    //  A scene starts on the way, near the end.
    SCENE,
};

enum class StepType{
    //  From HOME, through the talk of Professor Oak, to the bedroom.
    NEW_GAME,
    //  "walk", with "end". "degrees": the way to push or to face at its end,
    //  clockwise from up, or -1: the way the walk goes.
    WALK,
    //  Everything that comes by itself (talks, questions, battles), until the
    //  player stands on "walk": the walk that comes next.
    SCENE,
    //  The same, with a wild Pokemon that has to be caught.
    SCENE_CATCH,
    //  The options of the game: fast text, no battle effects.
    OPTIONS,
    //  Up and down "walk", through the tall grass, until "count" wild Pokemon
    //  are caught. "text": the ones to catch ("oddish|bellsprout"), or "" for
    //  any. It ends somewhere on "walk".
    CATCH,
    //  Up and down "walk" among the wild Pokemon, and catches up to "count" of
    //  them, for the experience. Fewer are fine too: it does not fail.
    TRAIN,
    //  The same, but only the kinds that are not caught yet, until "count" kinds
    //  are (the partner is one of them).
    KINDS,
    //  The player stands next to somebody who teaches the partner a move of the
    //  type Electric. "degrees": where that is. "walk": the one that comes next.
    //  It goes on without the move when there is none to get.
    LESSON,
    //  The player stands before the doors of a lift: into it, and to the floor in
    //  row "count" of its list (from 0). "degrees": the way to the doors. "walk":
    //  the one that starts on that floor.
    LIFT,
    //  The player has just come into a Pokemon Center: to the nurse, who heals
    //  the party, and out again. "walk": the one that starts at its door.
    HEAL,
};

struct StepData{
    StepType type;
    //  What it does, for the log and the stream.
    const char* label;
    const WalkData* walk;
    WalkEnd end;
    int16_t degrees;
    //  CATCH: see there. WALK, SCENE: "fighting" where a move of that type is the
    //  best start of a battle, and not one of the type Electric. SCENE: "kinds"
    //  where the story only goes on for who has caught enough kinds.
    const char* text;
    uint8_t count;
};
//  A checkpoint: the game saves after it.
struct SegmentData{
    const char* id;         //  "01.02"
    const char* name;
    const StepData* steps;
    size_t count;
    //  A badge that it wins, or "".
    const char* badge;
    //  It only trains, and ends where it starts: it is played again when the
    //  checkpoint after it loses a battle, or has too few kinds of Pokemon.
    bool training;
};



}
}
}
#endif
