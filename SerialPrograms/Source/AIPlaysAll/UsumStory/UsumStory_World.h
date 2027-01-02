/*  AIPlaysAll Pokemon Ultra Sun and Ultra Moon: where the player is, and what goes on
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What an Auto Story of these games has to know, out of the memory of a 3DS (read over
 *  the debugger of Luma3DS, AIPlaysAll_3DSMemory.h; nothing is written there): the place
 *  and the direction of the player, the zone, the flag of the Rotom Dex, whether a
 *  conversation or a battle runs, the counter and the flags of the story, and the
 *  buttons that the player holds.
 *
 *  The addresses are for version 1.2 of both games. They are facts out of usum-onescreen
 *  and PokeReader (measured in the running game), Solstice (the names of the classes),
 *  USUMAP and PKHeX (the flags and counters) and Irokira (the version): see CREDITS.md. No
 *  code of those is here. Every object is looked up by pointers from a fixed place, and
 *  its class is checked before its numbers are believed.
 *
 *  Experimental: measured by others in an emulator, and not tried on a 3DS yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_UsumStory_World_H
#define PokemonAutomation_AIPlaysAll_UsumStory_World_H

#include <stddef.h>
#include <stdint.h>
#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "../AIPlaysAll_UsumGame.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumStory{


//  The name of a zone for the player, such as "Route 2". "": not known.
std::string zone_name(int zone);


struct Place{
    //  East, up and south are more.
    float x = 0;
    float y = 0;
    float z = 0;
    //  Degrees: 0 south, 90 east, 180 north, -90 west.
    float yaw = 0;
};
//  On the ground, without the height.
double distance(const Place& a, const Place& b);

enum class Doing{
    //  Between two places, or at the title.
    LOADING,
    WALKING,
    //  A conversation, a shop, or something of the story.
    EVENT,
    //  The menu on the lower screen, the bag, the party and so on.
    MENU,
    BATTLE,
    UNKNOWN,
};
const char* doing_name(Doing doing);

//  The flag on the map of the Rotom Dex, in the same numbers as the player outdoors.
struct Goal{
    int map = 0;
    float x = 0;
    float z = 0;
    bool operator==(const Goal&) const = default;
};

struct Moment{
    //  On the clock of Console::now().
    double ms = 0;
    Doing doing = Doing::UNKNOWN;
    //  The name of the part of the game that is on the screen, such as "FieldRo".
    std::string scene;
    //  The class of the event that runs. 0: none.
    uint32_t event = 0;
    //  All Pokemon fainted.
    bool lost = false;
    //  -1: not known. (0 is a place: Route 1.)
    int zone = -1;
    std::optional<Place> place;
};

//  What the player holds: the bits of the 3DS (A 0, B 1, SELECT 2, START 3, RIGHT 4, LEFT 5,
//  UP 6, DOWN 7, R 8, L 9, X 10, Y 11), the circle pad (-1 to 1, up and right are more), and
//  the touch.
struct Held{
    uint32_t buttons = 0;
    double x = 0;
    double y = 0;
    int touch_x = -1;
    int touch_y = -1;
};
//  "A", "B", ...: those that are down now and were not before.
std::vector<std::string> pressed(uint32_t before, uint32_t now);

//  The story in numbers.
constexpr size_t WORKS = 1000;
constexpr size_t FLAGS = 4960;
struct Story{
    std::vector<uint16_t> works;    //  WORKS
    std::vector<uint8_t> flags;     //  a bit each
    uint32_t stamps = 0;

    bool flag(size_t number) const;
    //  Goes up with the main story.
    int counter() const;
};

struct Fighter{
    int species = 0;
    int level = 0;
    int hp = 0;
    int most_hp = 0;
};
struct Battle{
    //  Those that fight now, of both sides; a second pair in a battle of four.
    std::vector<Fighter> mine;
    std::vector<Fighter> others;
    //  How many Pokemon the other side has.
    int others_count = 0;
};


class World{
public:
    explicit World(UsumRng::Console& console);

    //  The game was started again: everything is looked up anew.
    void forget();

    //  The game is not there any more: it was closed, or reset.
    struct Gone{};

    //  All of these throw Gone.

    //  "Ultra Sun 1.2", or "" when it is not one that is known.
    std::string version();

    //  What was looked up, whether it is of the class that it should be.
    struct Check{
        std::string what;
        uint32_t address = 0;
        uint32_t is = 0;
        uint32_t should = 0;
        bool ok() const{ return is == should; }
    };
    std::vector<Check> check();

    Moment look();
    //  std::nullopt: the map is not on the lower screen, or no flag is on it.
    std::optional<Goal> goal();
    std::optional<Held> held();
    std::optional<Story> story();
    std::optional<Battle> battle();
    //  The people near the player, those first who are nearest.
    std::vector<Place> people(const Place& player);
    //  The parts of the game that are loaded now.
    std::vector<std::string> modules();
    bool has_module(const std::string& name);

    //  An object that the scene uses, by its class: at "offset" in a part of the game, or at
    //  that address when "module" is "". It follows the pointers of the scenes that are
    //  open, and of what they point to, for so many steps: a few dozen readings. When that
    //  takes long the 3DS searches its memory instead. Keep the address and ask is_class()
    //  the next time.
    std::optional<uint32_t> find_object(const char* module, uint32_t offset, int steps = 2);
    bool is_class(uint32_t address, const char* module, uint32_t offset);
    //  std::nullopt: nothing is there.
    std::optional<std::vector<uint8_t>> bytes(uint32_t address, size_t size){ return get(address, size); }

    //  A question with answers on the lower or the upper screen, or a text: where it is in
    //  the memory. It lets the 3DS search, which can take seconds.
    std::optional<uint32_t> find_list(double& took_ms);
    std::optional<uint32_t> find_text(double& took_ms);
    //  Can the 3DS search its memory itself? (Tried once, with something that is there.) On a
    //  real 2DS that takes about a second for 4 MB, and following the pointers one by one over
    //  Wi-Fi took 45 seconds.
    bool can_search();
    //  The numbers of an object for a report: small ones as they are, "p" for a pointer and
    //  "-" for any other, so that no text can be in it.
    std::string numbers_of(uint32_t address, size_t size);

private:
    struct Module{
        uint32_t address = 0;
        std::string name;
    };

    std::optional<std::vector<uint8_t>> get(uint32_t address, size_t size);
    std::optional<std::vector<uint8_t>> get(uint32_t address, size_t size, double& ms);
    uint32_t word(uint32_t address);
    //  The object whose class is at "module" + "offset".
    bool is_of(uint32_t vtable, const char* module, uint32_t offset);
    void load_modules();
    const Module* module_of(uint32_t vtable);
    std::optional<uint32_t> find_class(uint32_t vtable, double& took_ms);

private:
    UsumRng::Console& m_console;
    std::vector<Module> m_modules;
    //  What was found in the scene that is there now.
    uint32_t m_scene = 0;
    uint32_t m_field_state = 0;
    uint32_t m_player = 0;
    uint32_t m_map = 0;
    uint32_t m_map_stack = 0;
    //  -1: not tried yet.
    int m_can_search = -1;
};


}
}
}
#endif
