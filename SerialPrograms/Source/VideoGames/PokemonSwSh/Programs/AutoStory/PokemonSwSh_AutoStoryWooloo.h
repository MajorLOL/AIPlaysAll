/*  PokemonSwSh AutoStory: herding the Wooloo of Turffield's Gym
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Every step looks at a frame and then holds the stick for a moment: behind the
 *  nearest Wooloo, north to push it, or, without any in view, up and down the
 *  lanes of the pen.
 *
 *  Ported from GamePilot (https://github.com/dayfine/GamePilot, MIT,
 *  Copyright (c) 2026 dayfine), with its timings.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryWooloo_H
#define PokemonAutomation_PokemonSwSh_AutoStoryWooloo_H

#include <functional>
#include <optional>
#include "PokemonSwSh_AutoStoryBackend.h"
#include "PokemonSwSh_AutoStoryWoolooScreens.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


struct StoryHerdEyes{
    std::function<StoryPenLook()> pen;
    std::function<std::optional<StoryWoolooCount>()> board;
};

//  One pen, from its south end until its bales fall. "east_side": keep to the
//  east half of it.
StoryResult herd_story_wooloo(SwShStoryBackend& backend, const StoryHerdEyes& eyes, bool east_side);



}
}
}
#endif
