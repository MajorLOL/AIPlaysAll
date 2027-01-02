/*  AIPlaysAll Pokemon Ultra Sun and Ultra Moon: finds its way where the walls are not known
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Nobody has published where the walls of these games are. The memory says where the
 *  player is and which way the player looks, so the walker learns them: where it does not
 *  get on is a wall, and it looks for another way.
 *
 *  Experimental: not tried on a 3DS yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_UsumStory_Walker_H
#define PokemonAutomation_AIPlaysAll_UsumStory_Walker_H

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include "UsumStory_World.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace AIPlaysAll{
namespace UsumStory{


class Walker{
public:
    Walker(UsumRng::Console& console, World& world);
    ~Walker();

    enum class End{
        //  At the place, or where "until" said so.
        THERE,
        //  A door: another zone.
        OTHER_ZONE,
        //  Somebody talks, a film, a battle: the player cannot walk now.
        EVENT,
        //  Everything that it can get to was looked at, or the time is over.
        NO_WAY,
    };

    //  To a place in this zone.
    End go_to(const Place& target, double within, double most_ms);

    //  Looks around for a door or for something that happens, first to this side (degrees:
    //  0 south, 90 east, 180 north, -90 west) and last to the opposite side.
    End explore(double direction, double most_ms);
    //  The same, with the start and the doors that were taken before left alone.
    //  (In the zone that the player is in at the next go_to() or explore(). When it is the
    //  place where the player stands then, just through a door, the door is behind the player,
    //  so the middle is put a little back. Who stands inside of it can only walk out of it.)
    void avoid(const Place& place, double radius);
    void forget_avoided();

    //  Where the last press towards a door began, from one zone into another: where it stood,
    //  and which way it went. std::nullopt: it was never found.
    std::optional<Place> door(int from, int to) const;
    //  To such a door, and on against it until the zone changes.
    End through(const Place& door, double most_ms);

    //  Holds B while it walks. (B also answers "No", when a question comes meanwhile.)
    void run(bool on);

    //  Everything that was learned so far, to keep in a file and to go on with.
    std::string learned() const;
    bool learn(const std::string& json);

private:
    struct Map;
    UsumRng::Console& m_console;
    World& m_world;
    std::unique_ptr<Map> m_map;
};


void add_tests_Walker(UnitTestDatabase& database);


}
}
}
#endif
