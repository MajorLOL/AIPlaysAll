/*  PokemonLZA - A made-up city, for the pilot's tests
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Streets, buildings, parks and a zone, with things in the way that the
 *  minimap does not show, and a player that moves through it as in the game:
 *  the stick is relative to the camera, and walls stop or turn a run.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_PilotCity_H
#define PokemonAutomation_PokemonLZA_PilotCity_H

#include <cstdint>
#include <deque>
#include <optional>
#include <vector>
#include "Pokemon/AutoStory/Testing/Pokemon_StoryFakeBackend.h"
#include "VideoGames/PokemonLZA/Inference/Map/PokemonLZA_MinimapReader.h"
#include "PokemonLZA_CityMap.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


//  The same numbers on every computer, unlike the standard library's.
class PilotDice{
public:
    explicit PilotDice(uint32_t seed) : m_state(seed * 2654435761u + 12345u) {}

    uint32_t next(){
        m_state ^= m_state << 13;
        m_state ^= m_state >> 17;
        m_state ^= m_state << 5;
        return m_state;
    }
    //  From `least` to `most`, both included.
    int roll(int least, int most){
        return least + (int)(next() % (uint32_t)(most - least + 1));
    }
    bool chance(double part){
        return (double)(next() % 10000) < part * 10000;
    }

private:
    uint32_t m_state;
};


class PilotCity{
public:
    static constexpr int SIDE = 520;

    //  `clutter`: 0 = the minimap shows everything, 1 = a lot stands around.
    //  `zones`: Wild Zones behind a border with gates.
    PilotCity(uint32_t seed, double clutter, int zones = 0);

    //  By night a part of the city is a Battle Zone, with a border and gates too.
    void set_night(bool night){
        m_night = night;
    }
    const std::vector<CityPoint>& gates() const{
        return m_night ? m_gates_at_night : m_gates;
    }
    //  Outside a gate of the Battle Zone.
    CityPoint at_battle_zone() const;
    //  The other side of the gate next to `player`; none when none is near.
    std::optional<CityPoint> through_gate(const CityPoint& player) const;

    MinimapGround ground(int east, int south) const;
    //  A wall or something hidden from the minimap.
    bool solid(double east, double south) const;

    //  A place that can be reached from (east, south), `least` metres or more away on foot.
    CityPoint reachable_place(PilotDice& dice, const CityPoint& from, int least) const;
    CityPoint open_place(PilotDice& dice) const;

private:
    void fill(int left, int top, int width, int height, MinimapGround ground);
    void hide(int left, int top, int width, int height);
    //  Squares and lanes that no street leads to: a city has none.
    void fill_closed_squares();

    void add_zone(std::vector<MinimapGround>& ground, std::vector<CityPoint>& gates, PilotDice& dice, int size, MinimapGround inside);
    static size_t index(int east, int south){
        return (size_t)south * SIDE + (size_t)east;
    }

    std::vector<MinimapGround> m_ground;
    std::vector<MinimapGround> m_ground_at_night;
    std::vector<bool> m_hidden;
    std::vector<CityPoint> m_gates;
    std::vector<CityPoint> m_gates_at_night;
    bool m_night = false;
};


//  What the game shows over the city, one after another.
struct PilotScene{
    enum Kind{
        TEXT,       //  `count` lines
        MENU,       //  `count` rows, of which `right` goes on; another asks again
        CARD,       //  a tutorial card of `count` pages
        COMPLETE,   //  "Mission complete"
        FILM,       //  `count` seconds without anything that reads, or a long +
        FADE,       //  `count` tenths of a second
        BATTLE,     //  `count` hits, before `right` seconds are over (0: always won)
        ROOM,       //  a room to cross, `count` metres to the one to talk to
        LOSE_GUIDE, //  the minimap shows no mission until the guidance is on again
        SHOP,       //  A buys, B leaves
        TICKET,     //  the minimap shows no mission until `count` battles are won in the Battle Zone
        LIST,       //  nothing in it reads; A `count` times goes on, B leaves
    };
    Kind kind;
    int count = 1;
    int right = 0;
};

struct PilotCityOptions{
    uint32_t seed = 1;
    double clutter = 0.5;
    int zones = 0;
    //  Missions after each other: a talk at one gives the next.
    size_t missions = 1;
    //  What happens at each; the last repeats. None: three lines of text.
    std::vector<std::vector<PilotScene>> scenes = {};
    //  Wild Pokemon that attack, per run of the player.
    double wild = 0;
    //  Metres on foot between them.
    int far = 60;
    //  The marker in the picture of a room reads in this part of the looks.
    double room_marker = 1;
    //  A desk across each room, open at one end. The player runs on the spot
    //  before it: the picture does not stand still, and the camera stays.
    bool desk = false;
    //  The camera's direction on the minimap reads in this part of the looks.
    double camera_reads = 1;
    //  A metre at an edge reads as what is beside it in this part of the looks.
    double edges_off = 0;
    //  A metre of a zone's border reads as the zone in this part of the looks.
    double border_missed = 0;
    //  The streets read as lawn and the buildings not at all in this part of
    //  the looks, as in the first moment of a fade.
    double strange_looks = 0;
    //  Metres per second at a run.
    double speed = 7.5;
    //  The mission stands on a roof: no prompt ever.
    bool out_of_reach = false;
    //  Beside each mission somebody else has a menu that comes back: more of
    //  the same, a shop, or nothing. In a room somebody else is in the way.
    bool seller = false;
    //  The story does not let the night come.
    bool always_day = false;
};

//  The game: moves the player for each stick, and shows the minimap.
class PilotCityGame : public Pokemon::FakeStoryBackend{
public:
    PilotCityGame(const PilotCityOptions& options, CancellableScope& scope);

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override;
    virtual void stick(double degrees, Milliseconds duration, Milliseconds release, Pokemon::StoryPace pace) override;
    virtual void wait(Milliseconds duration) override;
    virtual ScreenObservation observe() override;

    //  What the minimap shows at the last observe().
    std::optional<MinimapView> minimap();
    //  Where the marker in the picture is; only in a room.
    std::optional<double> marker();
    //  An attack: false when it misses, or there is no battle.
    bool attack();
    bool guided() const{
        return m_guided;
    }
    void turn_on_guidance(){
        m_guided = true;
    }

    //  To the Battle Zone; false by day.
    bool fly_to_battle_zone();

    size_t missions_done() const{
        return m_done;
    }
    Milliseconds time() const{
        return m_time;
    }
    const CityPoint& player() const{
        return m_player;
    }
    const CityPoint& mission() const{
        return m_mission;
    }
    const PilotCity& city() const{
        return m_city;
    }

    size_t battles_lost() const{
        return m_lost;
    }
    size_t guest_talks() const{
        return m_guest_talks;
    }
    size_t bought() const{
        return m_bought;
    }
    bool fly_to_center();
    Milliseconds longest_room() const{
        return m_longest_room;
    }

private:
    bool at_mission() const;
    bool at_talker() const;
    bool at_seller() const;
    bool at_other_guest() const;
    void next_scene();
    void start_scene();
    void time_passes(Milliseconds duration);

    bool at_gate() const;
    bool night() const;

    const PilotCityOptions m_options;
    PilotDice m_dice;
    PilotCity m_city;
    CityPoint m_player;
    CityPoint m_mission;
    double m_facing = 0;
    double m_camera = 0;
    Milliseconds m_time = Milliseconds(0);
    size_t m_done = 0;
    size_t m_lost = 0;
    size_t m_bought = 0;
    bool m_selling = false;
    bool m_guided = true;
    int m_ticket = 0;
    bool m_ticket_battle = false;
    bool m_was_night = false;

    std::deque<PilotScene> m_scenes;
    Milliseconds m_scene_start = Milliseconds(0);
    Milliseconds m_last_press = Milliseconds(0);
    int m_row = 0;
    //  In a room: metres to the right and ahead of the door.
    CityPoint m_in_room;
    CityPoint m_talker;
    CityPoint m_other_guest;
    size_t m_guest_talks = 0;
    bool m_room_open = false;
    Milliseconds m_longest_room = Milliseconds(0);
    bool m_still = false;
};



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
