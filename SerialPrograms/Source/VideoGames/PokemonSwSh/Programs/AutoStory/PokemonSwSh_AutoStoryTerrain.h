/*  PokemonSwSh AutoStory: a map that is learned while walking
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The program has no map of the game. It knows how long it held the stick and
 *  how the ground went, so it can tell about where the player is, and it draws
 *  its own map of where they could walk and where they stood against something.
 *  No console in here: the search (PokemonSwSh_AutoStoryExplore.h) plays.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryTerrain_H
#define PokemonAutomation_PokemonSwSh_AutoStoryTerrain_H

#include <stddef.h>
#include <stdint.h>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "PokemonSwSh_AutoStoryMotion.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  Where the player is, from where the search started: in milliseconds of
//  walking to the right and up on the screen. A ladder or a door leads to
//  another level.
struct StoryPlace{
    int level = 0;
    double x = 0;
    double y = 0;

    bool operator==(const StoryPlace&) const = default;
};
//  That far in a direction, clockwise from up.
StoryPlace moved(const StoryPlace& place, double degrees, double ms);
//  On the same level.
double distance(const StoryPlace& a, const StoryPlace& b);
//  Clockwise from up, [0, 360).
double direction(const StoryPlace& from, const StoryPlace& to);

//  What lies between a line and a place: how far along the line, and how far to
//  the right of it.
struct StoryOffset{
    double along = 0;
    double aside = 0;
};
StoryOffset offset(const StoryPlace& from, double degrees, const StoryPlace& to);


//  How far the player got while the stick was held one way.
class StoryOdometer{
public:
    //  With a free camera the way the ground goes says nothing about the way the
    //  player goes: it is the way of the stick. "delay" is the shortest
    //  delay_ms() of other walks, if there were any: what is more than that, the
    //  player started late.
    StoryOdometer(double degrees, bool free_camera, std::optional<double> delay = std::nullopt);

    //  The next frame, as milliseconds on any clock. True: the player stands
    //  against something.
    bool add(double at_ms, const std::optional<GroundMotion>& motion);
    //  The stick was held for all of this time. The last moment of it had no
    //  frame.
    void finish(double duration_ms);

    bool stalled() const{
        return m_stalled;
    }
    double elapsed_ms() const{
        return m_elapsed;
    }
    //  From the first frame to the first one that moves. None: none did.
    std::optional<double> delay_ms() const{
        return m_delay;
    }
    //  From where the walk started.
    StoryPlace walked() const{
        return m_walked;
    }
    //  How far that can be off, to the right and up.
    StoryPlace uncertainty() const;

private:
    void advance(double ms, double degrees);

    const double m_degrees;
    const bool m_free_camera;
    const std::optional<double> m_usual_delay;
    WalkMonitor m_monitor;

    std::optional<double> m_first;
    double m_last = 0;
    double m_elapsed = 0;
    bool m_stalled = false;

    StoryPlace m_walked;
    double m_distance = 0;
    double m_unclear = 0;
    //  The start of a walk: it is not known yet whether the player moves.
    bool m_starting = true;
    bool m_stands = false;
    double m_start = 0;
    double m_start_moving = 0;
    //  Of that time, what is not a part of the way of a player who stands now.
    double m_too_late = 0;
    //  The first frame that moves.
    std::optional<double> m_delay;
    //  Of the time before it, what was not counted.
    double m_stood = 0;
    double m_first_step = 0;
    double m_first_speed = 0;
    //  The way the player goes. None: they stand.
    std::optional<double> m_heading;
    double m_pace = 1;
    //  The last frame that moved, and the speed of the ones before it together.
    double m_last_step = 0;
    double m_last_speed = 0;
    double m_speeds = 0;
    size_t m_steps = 0;
};


struct StoryCell{
    int level = 0;
    int x = 0;
    int y = 0;

    bool operator==(const StoryCell&) const = default;
};

enum class StoryGround{
    UNKNOWN,
    //  The player was there.
    WALKED,
    //  Next to where the player stood against something. Only a guess.
    GUESSED,
    //  The player stood against it.
    BLOCKED,
    //  They fell there.
    HOLE,
};

//  A ladder, a door or a fall.
struct StoryLink{
    StoryPlace from;
    double degrees = 0;
    //  With A.
    bool press = false;
    StoryPlace to;

    bool operator==(const StoryLink&) const = default;
};

//  Where the player stood against something, and pressed A at it.
struct StoryContact{
    StoryPlace place;
    double degrees = 0;

    bool operator==(const StoryContact&) const = default;
};

//  A straight piece of a way.
struct StoryPiece{
    double degrees = 0;
    double ms = 0;
    StoryPlace to;
    //  Through this link.
    std::optional<StoryLink> link;
};

//  Where a way leads to.
struct StoryWayGoal{
    //  None: the way does not end in this cell. Else what it costs to end there
    //  instead of in another one, in cells of walking.
    std::function<std::optional<double>(const StoryCell& cell)> cost;
    //  The least that is left from a cell, in cells of walking. Can be empty.
    std::function<double(const StoryCell& cell)> rest = {};
    //  Whether a cell is left out. Can be empty.
    std::function<bool(const StoryCell& cell)> closed = {};
};


class StoryTerrain{
public:
    //  About as wide as the player.
    static constexpr double CELL = 300;

    static StoryCell cell_at(const StoryPlace& place);
    static StoryPlace center_of(const StoryCell& cell);

    StoryGround ground(const StoryCell& cell) const;
    //  Cells that something is known about now, and was not when this map came
    //  from its file.
    size_t learned() const;
    size_t walked_cells() const;
    //  A number that no level has yet.
    int new_level() const;
    //  Whether a link leads there. The start is there anyway.
    bool has_level(int level) const;

    //  The player went straight from one place to the other. What was seen as
    //  blocked on that way was not. A hole stays: they stood next to it.
    void walk(const StoryPlace& from, const StoryPlace& to);
    //  Something is in the way in that direction. "to_sides": as many cells
    //  next to it are most likely blocked too.
    void block(const StoryPlace& place, double degrees, int to_sides);
    //  The player went so far, and fell there.
    void fall(const StoryPlace& from, double degrees, double ms);
    //  Blocked cells are not blocked any more: the ones that were only guessed,
    //  or all of them. Returns how many. Holes stay.
    size_t release(bool all);

    const std::vector<StoryContact>& contacts() const{
        return m_contacts;
    }
    void add_contact(const StoryPlace& place, double degrees);
    //  The nearest one with about this direction, no further than that ahead or
    //  behind, and to the sides.
    std::optional<StoryContact> contact_near(const StoryPlace& place, double degrees, double reach, double aside = 200) const;
    //  The ones around it with about this direction.
    size_t contacts_around(const StoryPlace& place, double degrees, double radius) const;
    //  A is worth another try there.
    void forget_contacts();

    const std::vector<StoryLink>& links() const{
        return m_links;
    }
    //  "back": and the way back through it. Nobody falls up.
    void add_link(const StoryLink& link, bool back = true);
    std::optional<StoryLink> link_near(const StoryPlace& place, double degrees) const;
    void remove_link(const StoryLink& link);

    //  The cheapest way (A*). Unknown ground is a bit dearer than ground that was
    //  walked, and so is a turn. None: there is no way. Empty: the place is in
    //  the goal.
    std::optional<std::vector<StoryPiece>> find_way(const StoryPlace& from, const StoryWayGoal& goal) const;

    JsonObject to_json() const;
    //  Throws ParseException if it is wrong.
    static StoryTerrain from_json(const JsonObject& json);

private:
    void set(const StoryCell& cell, StoryGround ground);

    std::unordered_map<uint64_t, StoryGround> m_ground;
    std::vector<StoryContact> m_contacts;
    std::vector<StoryLink> m_links;
    //  Of the file.
    std::unordered_set<uint64_t> m_known;
};


//  Lists of numbers, as they are kept in files.
JsonValue to_json(const StoryPlace& place);
StoryPlace story_place_from_json(const JsonValue& json);



}
}
}
#endif
