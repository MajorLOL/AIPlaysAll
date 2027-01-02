/*  Pokemon LGPE AutoStory: along a walk
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A walk of the story is a row of places, a step or so apart, and what the
 *  ground looks like at each (PokemonLGPE_AutoStoryGround.h). RouteTracker
 *  finds the player along it from each picture. RouteFollower holds the stick
 *  toward the place that comes next. So a step too many or a push aside is seen
 *  and set right, without counting steps or time.
 *
 *  Nothing here knows of a console: the tests walk with it through a made-up
 *  game.
 *
 */

#ifndef PokemonAutomation_PokemonLGPE_AutoStoryRoute_H
#define PokemonAutomation_PokemonLGPE_AutoStoryRoute_H

#include <stddef.h>
#include <optional>
#include <string>
#include <vector>
#include "PokemonLGPE_AutoStoryGround.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLGPE{


struct RoutePlace{
    //  Tiles to the right and up, seen from the first place.
    GroundPoint at;
    GroundView view;
    //  See WalkPlaceData.
    bool slide = false;
};
//  Where the floor moves the player, in tiles along the walk.
struct RouteSlide{
    double from;
    double to;
};


//  The places, and how far along the walk each is.
class Route{
public:
    Route() = default;
    //  "water": over the sea, where the ground is compared without its waves.
    explicit Route(std::vector<RoutePlace> places, bool water = false);

    const std::vector<RoutePlace>& places() const{ return m_places; }
    bool empty() const{ return m_places.empty(); }
    bool water() const{ return m_water; }
    //  The same places, from the last to the first.
    Route reversed() const;
    double length() const{ return m_along.empty() ? 0 : m_along.back(); }
    double along(size_t place) const{ return m_along[place]; }
    GroundPoint end() const{ return m_places.back().at; }

    //  The point of the walk this far along it.
    GroundPoint at(double along) const;
    //  How far along the walk is nearest to a point, looked for between "from"
    //  and "to".
    double nearest(const GroundPoint& point, double from, double to) const;

    const std::vector<RouteSlide>& slides() const{ return m_slides; }

private:
    std::vector<RoutePlace> m_places;
    std::vector<double> m_along;
    std::vector<RouteSlide> m_slides;
    bool m_water = false;
};


struct RoutePosition{
    GroundPoint at;
    //  How far along the walk, in tiles.
    double along = 0;
    //  How alike the picture and the place are, up to 1.
    double score = 0;
};

//  Where a picture is on a walk, without knowing anything before it. None: not
//  on it, or it could be two places.
std::optional<RoutePosition> find_on_route(const Route& route, const GroundView& view);
//  The same for the part of the walk between "from" and "to" tiles along it,
//  when the player is known to be there, if anywhere on this walk.
std::optional<RoutePosition> find_on_route(
    const Route& route, const GroundView& view, double from, double to
);
//  The same on the whole walk, where it may look alike in many places (a tunnel):
//  the one next to "about" tiles along it.
std::optional<RoutePosition> find_nearest_on_route(
    const Route& route, const GroundView& view, double about
);


class RouteTracker{
public:
    //  "about": how far along the walk the player was last seen, if that is known.
    //  "nearest": of all places that look alike, take the one next to that.
    explicit RouteTracker(
        const Route& route, std::optional<double> about = std::nullopt, bool nearest = false
    );

    //  The next picture. "moved": about how far the player went since the one
    //  before it.
    void update(const GroundView& view, const GroundPoint& moved);

    //  None: not found yet.
    const std::optional<RoutePosition>& position() const{ return m_position; }
    //  The pictures in a row in which the player was not seen on the walk.
    size_t missed() const{ return m_missed; }

private:
    std::optional<RoutePosition> find(const GroundView& view) const;
    //  With the pictures since the player stands still.
    std::optional<RoutePosition> find_at_sea() const;
    //  The same next to where the player should be by now, "reach" cells around it.
    std::optional<RoutePosition> find_around(
        const GroundView& view, const GroundPoint& expected, double about, int reach
    ) const;

private:
    const Route& m_route;
    std::optional<double> m_about;
    const bool m_nearest;
    std::optional<RoutePosition> m_position;
    size_t m_missed = 0;
    std::vector<GroundView> m_looks;
};


class RouteFollower{
public:
    //  Tiles a second with the stick held all the way.
    static constexpr double RUN_SPEED = 3.8;
    //  The same for a floor that moves the player.
    static constexpr double SLIDE_SPEED = 2.4;

    enum class State{
        LOOKING,        //  Not found on the walk yet: the stick is let go.
        GOING,
        ARRIVED,
        //  Does not come forward, or is not seen on the walk for too long.
        STUCK,
        LOST,
    };
    struct Order{
        State state = State::LOOKING;
        //  Where to hold the stick: degrees clockwise from up, and how far (0 to 1).
        double degrees = 0;
        double tilt = 0;
    };

    //  "stop_at_end": ARRIVED next to the last place. Otherwise the walk ends in
    //  something else (a door, a scene): it goes on the same way past its end.
    //  "about" and "nearest": see RouteTracker.
    //  "exact": the next step needs the middle of the last tile.
    RouteFollower(
        const Route& route, bool stop_at_end,
        std::optional<double> about = std::nullopt, bool nearest = false, bool exact = false
    );

    //  The next picture, at a time in milliseconds on any clock.
    Order update(const GroundView& view, double at_ms);

    const std::optional<RoutePosition>& position() const{ return m_tracker.position(); }
    //  How often it had to free itself.
    size_t times_stuck() const{ return m_times_stuck; }
    std::string status() const;

private:
    Order steer(double at_ms);
    //  The point to go to on a walk with floors that move the player. Those must
    //  be entered where the walk does, and no other may be touched on the way.
    GroundPoint aim_among_slides(const GroundPoint& now, double along);

private:
    const Route& m_route;
    const bool m_stop_at_end;
    const bool m_exact;
    RouteTracker m_tracker;

    std::optional<double> m_first_ms;
    double m_last_ms = 0;
    //  What the stick does since the last picture, as tiles a second.
    GroundPoint m_speed;
    bool m_slides = false;          //  The floor moves the player now.

    //  The last time the player came forward, and to where.
    double m_forward_ms = 0;
    double m_forward_to = 0;
    std::optional<double> m_lost_since;

    //  Out of a corner: another way for a moment.
    size_t m_times_stuck = 0;
    std::optional<double> m_escape_until;
    double m_escape_degrees = 0;
};


//  0 to 180: how far two directions are apart.
double degrees_apart(double a, double b);
//  Degrees clockwise from up.
double direction_of(const GroundPoint& way);
GroundPoint way_of(double degrees);



}
}
}
#endif
