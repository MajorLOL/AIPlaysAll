/*  PokemonSwSh AutoStory: what a pen of Turffield's Gym looks like
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The Wooloo are white and roll north onto a blue mat. A board beside it counts
 *  them ("17/20"), and behind it stands a stack of orange hay bales, which
 *  falls when the last one is there.
 *
 *  Ported from GamePilot (https://github.com/dayfine/GamePilot, MIT,
 *  Copyright (c) 2026 dayfine), with its timings.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryWoolooScreens_H
#define PokemonAutomation_PokemonSwSh_AutoStoryWoolooScreens_H

#include <stddef.h>
#include <optional>
#include <vector>

namespace PokemonAutomation{
    class ImageViewRGB32;
namespace NintendoSwitch{
namespace PokemonSwSh{


//  In pixels of a 1920 x 1080 frame.
struct StoryPoint{
    double x = 0;
    double y = 0;

    bool operator==(const StoryPoint&) const = default;
};

//  One Wooloo, or more of them that touch.
struct StoryWool{
    //  The middle of its box.
    double x = 0;
    double y = 0;
    double area = 0;
    //  Half of the longer side of its box.
    double radius = 0;
    //  Its box touches the left, right or bottom edge of the frame.
    bool cut = false;
    //  Only the bottom edge.
    bool cut_below = false;

    bool operator==(const StoryWool&) const = default;
};

struct StoryPenLook{
    //  The player herds: no dialog, fade or battle.
    bool on_field = false;
    //  The Wooloo that are not at the mat, from the top to the bottom.
    std::vector<StoryWool> wool = {};
    //  How many blobs of them are at the mat.
    size_t landed = 0;
    //  The player's shirt.
    std::optional<StoryPoint> player = std::nullopt;
    //  The bales below the top strip of the frame, and in it.
    bool bales = false;
    bool bales_far = false;
    //  The scene in which they fall, but not every shot of it.
    bool falling = false;
    //  A mat beside or ahead of the player, so near that bales that stand
    //  behind it would show.
    bool mat_near = false;
    //  The mat of the last pen, south of the player.
    bool mat_behind = false;
};
StoryPenLook read_story_pen(const ImageViewRGB32& frame);


struct StoryWoolooCount{
    size_t herded = 0;
    size_t total = 0;

    bool operator==(const StoryWoolooCount&) const = default;
};
//  None: the board is not in view, or cannot be read.
std::optional<StoryWoolooCount> read_wooloo_board(const ImageViewRGB32& frame);



}
}
}
#endif
