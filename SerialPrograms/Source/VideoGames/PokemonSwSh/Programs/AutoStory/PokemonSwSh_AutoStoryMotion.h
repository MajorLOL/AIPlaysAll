/*  PokemonSwSh AutoStory: how the ground moves under the player
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Where the camera of the game does not turn, the picture moves the other way
 *  than the player does. This is how a walk knows that the player stands
 *  against something, or slides along a wall.
 *
 *  Ported from GamePilot (https://github.com/dayfine/GamePilot, MIT,
 *  Copyright (c) 2026 dayfine): its motion flow probe, stall detector, wall
 *  slide detector and walk monitor, with their numbers.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryMotion_H
#define PokemonAutomation_PokemonSwSh_AutoStoryMotion_H

#include <memory>
#include <optional>

namespace PokemonAutomation{
    class ImageViewRGB32;
namespace NintendoSwitch{
namespace PokemonSwSh{


//  How the picture moved since the frame before it.
struct GroundMotion{
    //  How sure the match of the two frames is, 0 to 1.
    double response = 0;
    //  Parts of the screen per second.
    double speed = 0;
    //  The way the player went, clockwise from up, [0, 360). None: no motion.
    std::optional<double> heading = std::nullopt;
};

//  Compares each frame with the one before it.
class GroundMotionReader{
public:
    GroundMotionReader();
    ~GroundMotionReader();

    //  Too soon after the last frame to see a motion: a frame to leave out.
    bool too_soon(double at_ms) const;

    //  None: the first frame, or no picture.
    std::optional<GroundMotion> read(const ImageViewRGB32& frame, double at_ms);

private:
    struct Data;
    std::unique_ptr<Data> m_data;
};


//  0 to 180: how far two directions are apart.
double angle_between(double degrees0, double degrees1);


//  Follows one stretch of a walk: the stick held one way.
class WalkMonitor{
public:
    //  With a free camera, which turns along with the player, the way the
    //  ground goes says nothing about the way the player goes.
    WalkMonitor(double heading, bool stall_check, bool free_camera = false)
        : m_heading(heading)
        , m_stall_check(stall_check)
        , m_free_camera(free_camera)
    {}

    //  The next frame of the walk, as milliseconds on any clock. Returns true
    //  when the player has stood still for long enough to say so (never
    //  without the stall check).
    bool add(double at_ms, const std::optional<GroundMotion>& motion);

    //  The stick was held for all of this time. The last frame came some time
    //  before that, up to 130 ms on a console: until the end the player went on
    //  with what they did in it. Returns the same as add().
    bool finish(double duration_ms);

    //  How much of the walk is done: the time in which the player went the way
    //  of the stick. Without the stall check, all the time of the walk.
    double progress_ms() const{
        return m_stall_check ? m_moved_ms : m_elapsed_ms;
    }
    double elapsed_ms() const{
        return m_elapsed_ms;
    }
    double stalled_ms() const{
        return m_stalled_ms;
    }
    //  The time of the walk without the moment in which the player stood still
    //  at its end.
    double ridden_ms() const{
        return m_stall_check ? m_elapsed_ms - m_stalled_ms : m_elapsed_ms;
    }
    //  The way the player slid along a wall, if they did.
    std::optional<double> slide_heading() const{
        return m_slide_heading;
    }

private:
    const double m_heading;
    const bool m_stall_check;
    const bool m_free_camera;

    std::optional<double> m_first;
    double m_last = 0;
    double m_elapsed_ms = 0;
    double m_moved_ms = 0;
    double m_stalled_ms = 0;
    double m_sliding_ms = 0;
    bool m_sliding = false;
    //  Not against the way of the stick.
    bool m_forward = true;
    std::optional<double> m_slide_heading;
};



}
}
}
#endif
