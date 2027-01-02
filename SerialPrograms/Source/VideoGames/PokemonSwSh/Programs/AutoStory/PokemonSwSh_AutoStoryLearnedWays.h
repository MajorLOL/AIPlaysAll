/*  PokemonSwSh AutoStory: what the walks without a route learned
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A JSON text with a map for each of them, and the way that worked. The backend
 *  keeps the text.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryLearnedWays_H
#define PokemonAutomation_PokemonSwSh_AutoStoryLearnedWays_H

#include <stddef.h>
#include <stdint.h>
#include <optional>
#include <string>
#include <vector>
#include "PokemonSwSh_AutoStoryTerrain.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  A piece of the way that worked.
struct StoryWayLeg{
    double degrees = 0;
    double ms = 0;
    //  About there on the map.
    StoryPlace to;
    //  Until the player stands against something.
    bool wall = false;
    //  At the end of it through a ladder, a door or the floor.
    bool link = false;
    //  With A at the end of it.
    bool press = false;

    bool operator==(const StoryWayLeg&) const = default;
};

//  Where the player went in a search. Without the detours it is the way that worked:
//  it was really walked, also where the map got it wrong.
class StoryTrail{
public:
    //  "careful": a step next to the way is worse than a detour.
    explicit StoryTrail(bool careful = false)
        : m_careful(careful)
    {}

    //  Straight on. "uncertainty" is how far the end can be off from the other
    //  places of the map, "wall": something was in the way at the end.
    void add(const StoryPlace& from, const StoryPlace& to, double uncertainty, bool wall);
    //  Through a ladder, a door or the floor, at the end of the last stretch.
    void add_link(double degrees, bool press, const StoryPlace& to);
    //  From here on every place can be off by so much more from the ones before.
    void add_error(double ms);
    //  The place where the player is now is known better.
    void correct(const StoryPlace& place, double uncertainty);
    //  Something that has to happen happened here. The way there stays.
    void add_event();
    //  The places from here on have nothing to do with the ones before.
    void start_new_map();

    std::vector<StoryWayLeg> way() const;

private:
    struct Point{
        StoryPlace place;
        //  From the start on, without what was corrected on the way: from one
        //  point to the next it is the better one.
        StoryPlace path;
        size_t stretch = 0;
        size_t events = 0;
        size_t map = 0;
        //  All of the way up to here.
        double walked = 0;
        double errors = 0;
        double uncertainty = 0;
        double degrees = 0;
        bool wall = false;
        bool link = false;
        bool press = false;
    };
    bool is_detour(const Point& from, const Point& to) const;

    const bool m_careful;
    std::vector<Point> m_points;
    size_t m_stretches = 0;
    size_t m_events = 0;
    size_t m_maps = 0;
    //  The sum of their squares.
    double m_errors = 0;
};


struct StoryLearnedWay{
    //  The hints it was learned with. Others can mean another place.
    std::string hints;
    StoryTerrain terrain;
    //  Where each of the hints led to. None: it could not be followed yet.
    std::vector<std::optional<StoryPlace>> reached;
    //  Where a fall through the floor ends, from the start and from each of the
    //  hints on. A level of its own: the game puts the player on a spot of its
    //  choice, so the ground from there on is learned from there.
    std::vector<std::optional<StoryPlace>> landings;
    //  From the start to the end. Empty: no search came to its end yet.
    std::vector<StoryWayLeg> way;
    //  Doors that a search ended at and that led somewhere else. The way can still end
    //  at one of them: it is not used then.
    std::vector<StoryPlace> wrong_doors;
    //  Of a search for a ladder: another number as soon as its end is another ladder.
    int64_t ladder = 0;
    //  The number of the ladder that led to the start. Behind another one the map is of
    //  another place.
    int64_t from = 0;
};

//  None: there is nothing of it in the text, or it cannot be used (broken, of
//  another version, or learned with other hints).
std::optional<StoryLearnedWay> read_learned_way(const std::string& text, const std::string& id, const std::string& hints);
//  The text with this one in place of the old one. The others stay, if the text
//  can be read.
std::string write_learned_way(const std::string& text, const std::string& id, const StoryLearnedWay& way);

//  As the args "legs" of a step "walk" have it: [[0, 3000], [90, 1200]]. A ladder
//  or a door is told in words between them.
std::string legs_of(const std::vector<StoryWayLeg>& way);



}
}
}
#endif
