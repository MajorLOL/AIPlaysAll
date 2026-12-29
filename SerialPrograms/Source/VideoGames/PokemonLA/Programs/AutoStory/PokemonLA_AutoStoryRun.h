/*  Pokemon Legends: Arceus - AutoStory, from step to step
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Plays the segments of PokemonLA_AutoStoryData.h one after the other. Before
 *  each step of the story it looks at the map, which says what is next: that is
 *  where the story goes on, also when it is not what the script expected.
 *
 *  Nothing here knows a button or a picture: a StoryGame does what is asked. On a
 *  console that is PokemonLA_AutoStoryConsole.h, in the tests a pretend game.
 *
 */

#ifndef PokemonAutomation_PokemonLA_AutoStoryRun_H
#define PokemonAutomation_PokemonLA_AutoStoryRun_H

#include <stddef.h>
#include <functional>
#include <string>
#include "PokemonLA_AutoStoryData.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{


enum class StoryEnd{
    DONE,
    //  It did not work out, but nothing is broken: another try can help.
    AGAIN,
    //  A battle was lost, or the player was knocked out: he is at a camp now.
    LOST,
};

//  What the map says.
struct StorySight{
    std::string title;
    std::string objective;
};

class StoryGame{
public:
    virtual ~StoryGame() = default;

    virtual void log(const std::string& text) = 0;

    virtual StorySight look() = 0;

    //  Goes to the mark of the mission, and through what is said and fought there,
    //  until the player can walk again.
    virtual StoryEnd follow(const AutoStoryData::Step& step) = 0;
    virtual StoryEnd choose_starter(const AutoStoryData::Step& step) = 0;
    virtual StoryEnd catch_pokemon(const AutoStoryData::Step& step) = 0;
    virtual StoryEnd noble(const AutoStoryData::Step& step) = 0;
    virtual StoryEnd special(const AutoStoryData::Step& step) = 0;
    virtual StoryEnd travel(const AutoStoryData::Step& step) = 0;

    //  Until the first Pokemon has "level". Its level is known afterwards.
    virtual StoryEnd train(const AutoStoryData::Step& step, int level) = 0;
    //  A while of research, with a report to the professor at its end. "ready":
    //  he says that it is enough for another star.
    virtual StoryEnd research(const AutoStoryData::Step& step, bool& ready) = 0;
    virtual StoryEnd balls(const AutoStoryData::Step& step) = 0;
    virtual StoryEnd rest(const AutoStoryData::Step& step) = 0;

    virtual void save() = 0;

    //  The end of the try: the story does not go on. Does not return.
    [[noreturn]] virtual void fail(const std::string& why, bool lost) = 0;
};


struct StoryPlace{
    size_t segment = 0;
    size_t step = 0;
    bool operator==(const StoryPlace& other) const{ return segment == other.segment && step == other.step; }
    bool operator<(const StoryPlace& other) const{
        return segment != other.segment ? segment < other.segment : step < other.step;
    }
};

struct StoryRules{
    int extra_levels = 0;
    //  How often a step can be lost before the try ends.
    int losses = 5;
    //  The last segment to play.
    size_t last_segment = 0;
};
struct StoryEvents{
    //  Called before each step.
    std::function<void(const StoryPlace&)> step;
    //  Saved: "next" is where to go on from.
    std::function<void(const StoryPlace& next)> saved;
    //  A segment is behind the player.
    std::function<void(size_t segment)> segment_done;
};

//  Plays from "place" to the end of the last segment, and keeps "place" where the
//  story is. What fail() throws comes through.
void play_story(StoryGame& game, StoryPlace& place, const StoryRules& rules, const StoryEvents& events);

//  A step that gets the player ready, not one of the story itself.
bool is_preparation(AutoStoryData::StepType type);


}
}
}
#endif
