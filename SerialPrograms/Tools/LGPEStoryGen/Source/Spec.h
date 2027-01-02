/*  LGPE Story Generator: the story
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#ifndef PokemonAutomation_LGPEStoryGen_Spec_H
#define PokemonAutomation_LGPEStoryGen_Spec_H

#include <stddef.h>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace LGPEStoryGen{


//  A walk of the recording: from and to which second of it, for each stretch
//  (a battle or a talk on the way is left out). From a later second to an
//  earlier one is the same way back.
struct Stretch{
    double from;
    double to;
    //  Where it begins, in tiles to the right and up of the end of the stretch
    //  before it. Only where a scene took the player further than the ground of
    //  the two has in common (about 2 tiles): it is then looked for around here,
    //  and the places between the two are put together from both.
    double right = 0;
    double up = 0;

    //  Without seconds (0, 0) it is the end of a walk that nobody went: so far
    //  straight on, on ground that is seen from the places before it.
    bool has_pictures() const{ return from > 0 || to > 0; }
};
//  The seconds in which an arrow on the floor moved the player.
struct Slide{
    double from;
    double to;
};
struct WalkSource{
    const char* name;
    std::vector<Stretch> seconds;
    std::vector<Slide> slides = {};
};
extern const std::vector<WalkSource> WALK_SOURCES;
//  Those over the sea, where the ground has waves that move.
extern const std::vector<std::string> WALKS_ON_WATER;


struct Step{
    //  A StepType of PokemonLGPE_AutoStoryScript.h.
    std::string type;
    //  What it does, for the log, the stream and the guide.
    std::string label;
    //  The walk, or for a scene and a Pokemon Center: the walk that comes
    //  after it.
    std::string walk;
    //  WALK: a WalkEnd, and the way to face or to push there, in degrees
    //  clockwise from up (-1: the way the walk goes). PUSH: the way the block goes.
    std::string end = "STAND";
    int degrees = -1;
    //  CATCH: the names. WALK and SCENE: "fighting" where a move of that type is
    //  the best start of a battle. FLY: the town. PUSH: "switch" where the block
    //  has to get onto one.
    std::string text = "";
    //  CATCH and TRAIN. LIFT: the row of the floor, from 0; with the text "end"
    //  counted from the last one. PUSH: how many tiles.
    int count = 0;
};
struct Segment{
    std::string id;
    std::string name;
    //  Where the player stands when it starts, for the guide.
    std::string start;
    std::vector<Step> steps;
    //  The badge that it wins.
    std::string badge = "";
    //  It only trains, and ends where it starts: it is played again when the
    //  checkpoint after it loses a battle.
    bool training = false;
};
struct Chapter{
    std::string name;
    std::vector<Segment> segments;
};
extern const std::vector<Chapter> STORY;


}
}
#endif
