/*  Pokemon LGPE AutoStory: what its steps play on
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A Switch (PokemonLGPE_AutoStoryConsoleBackend.h), or the made-up game of the
 *  tests.
 *
 */

#ifndef PokemonAutomation_PokemonLGPE_AutoStoryBackend_H
#define PokemonAutomation_PokemonLGPE_AutoStoryBackend_H

#include <stddef.h>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/Time.h"
#include "Pokemon/AutoStory/Engine/Pokemon_StoryBackend.h"
#include "Pokemon/AutoStory/Pokemon_StoryFailure.h"
#include "PokemonLGPE_AutoStoryGround.h"
#include "PokemonLGPE_AutoStoryScreens.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLGPE{


//  None: it went well.
using StoryResult = std::optional<Pokemon::StoryFailure>;


//  What one picture of the game shows.
struct StoryLook{
    //  Milliseconds on any clock.
    double at_ms = 0;
    StoryScreen screen;
    GroundView ground;
    std::optional<double> opponent_hp;
};


class LgpeStoryBackend : public Pokemon::StoryBackend{
public:
    //  The next picture, without waiting for the stick that steer() holds.
    virtual StoryLook look() = 0;

    //  Holds the stick there, until the next steer(), let_go() or press():
    //  degrees clockwise from up, and how far (0 to 1).
    virtual void steer(double degrees, double tilt) = 0;
    virtual void let_go() = 0;

    //  Whether the wild Pokemon of the catch menu is one of these ("oddish").
    //  It reads the name at the top right.
    virtual bool wild_is_one_of(const std::vector<std::string>& slugs) = 0;

    //  Types on the keyboard of the console, which is open, and closes it.
    virtual StoryResult type_name(const std::string& name) = 0;

    //  Swings the Joy-Con to throw the ball. There are THROW_WAYS ways to do it.
    static constexpr size_t THROW_WAYS = 8;
    virtual void swing(size_t way) = 0;


    //  Presses as the menus of the game take them.
    void tap(Button button, Milliseconds release){
        press(button, Milliseconds(100), release);
    }
    //  One place on in a menu: 0 up, 90 right, 180 down, 270 left.
    void flick(double degrees, Milliseconds release){
        stick(degrees, Milliseconds(100), release, Pokemon::StoryPace::RUN);
    }
};



}
}
}
#endif
