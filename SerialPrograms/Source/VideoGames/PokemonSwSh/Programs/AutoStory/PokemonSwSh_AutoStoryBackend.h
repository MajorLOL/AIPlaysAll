/*  PokemonSwSh AutoStory: what its steps play on
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The console (PokemonSwSh_AutoStoryConsoleBackend.h), or a made-up game in
 *  the tests.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryBackend_H
#define PokemonAutomation_PokemonSwSh_AutoStoryBackend_H

#include <functional>
#include <optional>
#include "Common/Cpp/Time.h"
#include "Pokemon/AutoStory/Engine/Pokemon_StoryBackend.h"
#include "Pokemon/AutoStory/Pokemon_StoryFailure.h"
#include "PokemonSwSh_AutoStoryMotion.h"
#include "PokemonSwSh_AutoStoryScreens.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  None: it went well.
using StoryResult = std::optional<Pokemon::StoryFailure>;


//  A frame while the stick is held.
struct StoryWalkFrame{
    //  Milliseconds on any clock.
    double at_ms = 0;
    std::optional<GroundMotion> motion = std::nullopt;
    //  A battle menu, a fade or a dialog.
    bool left_overworld = false;
};


class SwShStoryBackend : public Pokemon::StoryBackend{
public:
    virtual void dpad(DpadPosition direction, Milliseconds hold, Milliseconds release) = 0;

    //  The screen once every input sent so far has been done.
    virtual StoryScreen read_screen() = 0;
    virtual StoryNewGameScreen read_new_game_screen() = 0;

    //  Holds the move stick, and lets it go as soon as "stop" returns true
    //  for a frame. Returns whether it did.
    virtual bool hold_stick(
        double degrees, Milliseconds duration,
        const std::function<bool(const StoryWalkFrame& frame)>& stop
    ) = 0;

    virtual WallClock now() = 0;
    //  A timeout fitted to the hardware (AIPlaysAll_WaitTimes.h).
    virtual Milliseconds fitted_timeout(Milliseconds timeout){
        return timeout;
    }


    //  Presses as the menus of the game take them.
    void tap(Button button, Milliseconds release){
        press(button, Milliseconds(80), release);
    }
    void tap(DpadPosition direction, Milliseconds release){
        dpad(direction, Milliseconds(80), release);
    }
    //  Whether "check" held for a screen within the time. At least one look.
    bool wait_for_screen(Milliseconds timeout, const std::function<bool(const StoryScreen& screen)>& check){
        return wait_for(timeout, [&]{ return check(read_screen()); });
    }
    bool wait_for(Milliseconds timeout, const std::function<bool()>& check){
        const WallClock deadline = now() + fitted_timeout(timeout);
        while (!check()){
            if (now() >= deadline){
                return false;
            }
            wait(Milliseconds(250));
        }
        return true;
    }
};



}
}
}
#endif
