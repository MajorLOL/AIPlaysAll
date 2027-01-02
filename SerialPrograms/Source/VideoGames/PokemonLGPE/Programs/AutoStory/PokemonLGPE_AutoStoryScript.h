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
    //  Over the sea, on the partner's Sea Skim.
    bool water = false;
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
    //  are (the partner is one of them). "text": "a while" where it goes on with
    //  the next step once nothing new shows up any more.
    KINDS,
    //  The player stands next to somebody who teaches the partner a move of the
    //  type Electric, or the one of "text". "degrees": where that is. "walk": the
    //  one that comes next.
    //  It goes on without the move when there is none to get.
    LESSON,
    //  The player stands before the doors of a lift: into it, and to the floor in
    //  row "count" of its list (from 0), or with the text "end" in the row that
    //  many above the last one. "degrees": the way to the doors. "walk": the one
    //  that starts on that floor.
    LIFT,
    //  With the partner's Sky Dash, from anywhere outdoors, to the town "text".
    //  "walk": the one that starts where it lands.
    FLY,
    //  The player stands before the clerk of a Poke Mart, who sells "text": a ball,
    //  or Full Restores. "count": how many times ten of them it buys, and one more,
    //  or as many as there is money for. "degrees": where the clerk is. "walk": the one
    //  that comes next. It goes on without them when nobody sells any.
    SHOP,
    //  The player has just come into a Pokemon Center: to the nurse, who heals
    //  the party, and out again. "walk": the one that starts at its door.
    HEAL,
    //  The player stands next to a big block of stone, which is at "degrees":
    //  pushes it "count" tiles that way, one after the other. "text": "switch"
    //  where it goes on until the block lies on a switch and something comes of it.
    //  "walk": the one that starts where the player stands after it.
    PUSH,
    //  In the world: uses medicine out of the bag on who needs it, the last kind in
    //  the bag first. That is what was bought last. It goes on without it when
    //  nothing in there helps.
    ITEMS,
    //  The last battle, and everything after it until the credits. The game saves by
    //  itself there.
    THE_END,
};

struct StepData{
    StepType type;
    //  What it does, for the log and the stream.
    const char* label;
    const WalkData* walk;
    WalkEnd end;
    int16_t degrees;
    //  CATCH: see there. WALK, SCENE: "fighting" where a move of that type is the
    //  best start of a battle, and not one of the type Electric, and "grass" where
    //  that is one of the type Flying or Psychic. LESSON: "grass" for such a move.
    //  SCENE: "kinds" where the story only goes on for who has caught enough kinds,
    //  "show" where somebody wants to see a Pokemon, and "quiz" for the questions of
    //  Blaine. SCENE and the WALK after it: "level" where that has to be a strong one.
    //  KINDS: "a while", see there. FLY: the town. LIFT: "end" where its list is
    //  longer than the screen. SHOP: what to buy. PUSH: "switch", see there.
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
    //  checkpoint after it loses a battle, or has too few kinds of Pokemon or too
    //  weak ones.
    bool training;
};



}
}
}
#endif
