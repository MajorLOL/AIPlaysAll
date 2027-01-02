/*  AIPlaysAll Pokemon Ultra Sun and Ultra Moon: writes down where the player walks
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Nobody has published the walls, doors and people of these games, so an Auto Story has
 *  to learn its walks from players. The recorder only watches (UsumStory_World.h): the
 *  player plays, and it writes one line of JSON for each thing that matters:
 *
 *    walk      the place, the direction and the circle pad: twice a second while the
 *              player moves, and at every turn
 *    zone      from one place into another (a door, or the edge of a map)
 *    flag      the flag on the map of the Rotom Dex moved
 *    press     a button or the touch, outside walking too: which answer was given
 *    begin/end a conversation, a menu or a battle, with who stood near, who fought, and
 *              the counters and flags of the story that changed
 *
 *  No name, trainer ID, address of the 3DS or friend code is in it, and no touch while the
 *  keyboard is open. The format is "aiplaysall-usum-walk/1".
 *
 *  Experimental: not tried on a 3DS yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_UsumStory_Recorder_H
#define PokemonAutomation_AIPlaysAll_UsumStory_Recorder_H

#include <functional>
#include <map>
#include "UsumStory_World.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumStory{


//  What can be read of the story in the game that runs now, in lines for the report of
//  "Connect the 3DS". Presses nothing. No name, no ID and no address of the 3DS is in it.
std::vector<std::string> look_at_the_story(UsumRng::Console& console);


class Recorder{
public:
    //  "write" gets each line, without the end of the line.
    Recorder(UsumRng::Console& console, std::function<void(const std::string& line)> write);

    //  The first line: the program, the game, and where the story is. False: the game's
    //  memory is not as expected (the log says what).
    bool begin(const std::string& program);

    //  The program walks itself: to all four sides for a second each. It shows how fast the
    //  player goes, and to which side "up" is for the camera.
    void walk_to_all_sides();

    //  One look at the game, and the lines that come from it. Gives how long to wait
    //  until the next one, in milliseconds. Throws World::Gone.
    double step();

    //  The game was away (a reset, or a connection that was lost).
    void was_away();

    void end();

    struct Totals{
        size_t lines = 0;
        size_t doors = 0;
        size_t events = 0;
        size_t battles = 0;
        double walked = 0;
    };
    const Totals& totals() const{ return m_totals; }
    //  For the log: where the player is now.
    std::string where() const;

private:
    void line(const std::string& what);
    std::string time() const;
    void look_at_the_buttons();
    void walked(const Moment& now);
    void begin_something(const Moment& now);
    void end_something(const Moment& now);
    //  ,"works":{...},"flags":{...}: what is not as it was. "": nothing.
    void write_the_story();
    std::string story_changes();
    std::string battle_text() const;

private:
    UsumRng::Console& m_console;
    World m_world;
    const std::function<void(const std::string&)> m_write;
    Totals m_totals;
    double m_started = 0;

    //  The last look, and the last one on foot.
    Moment m_last;
    std::optional<Place> m_written;
    double m_written_ms = 0;
    Held m_written_held;
    bool m_moved = false;
    int m_zone = -1;
    Place m_zone_place;
    std::optional<Goal> m_goal;
    double m_goal_ms = -1e9;
    std::optional<Held> m_held;
    bool m_buttons_work = true;
    //  A keyboard is open: what is touched is a name.
    bool m_keyboard = false;
    double m_keyboard_ms = -1e9;

    //  What goes on besides walking, since when, and since when the player walks again.
    Doing m_something = Doing::WALKING;
    double m_something_ms = 0;
    double m_walks_ms = -1;
    bool m_lost = false;
    //  The Pokemon that fought, by species, with their highest level.
    std::map<int, int> m_mine;
    std::map<int, int> m_others;
    std::optional<Story> m_story;
};


}
}
}
#endif
