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
#include <utility>
#include <vector>

namespace PokemonAutomation{
namespace LGPEStoryGen{


//  A walk of the recording: from and to which second of it, for each stretch
//  (a battle or a talk on the way is left out). From a later second to an
//  earlier one is the same way back.
struct WalkSource{
    const char* name;
    std::vector<std::pair<double, double>> seconds;
};
extern const std::vector<WalkSource> WALK_SOURCES;


struct Step{
    //  A StepType of PokemonLGPE_AutoStoryScript.h.
    std::string type;
    //  What it does, for the log, the stream and the guide.
    std::string label;
    //  The walk, or for a scene and a Pokemon Center: the walk that comes
    //  after it.
    std::string walk;
    //  WALK: a WalkEnd, and the way to face or to push there, in degrees
    //  clockwise from up (-1: the way the walk goes).
    std::string end = "STAND";
    int degrees = -1;
    //  CATCH.
    std::string text = "";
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
};
struct Chapter{
    std::string name;
    std::vector<Segment> segments;
};
extern const std::vector<Chapter> STORY;


}
}
#endif
