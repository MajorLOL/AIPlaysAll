/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: a room of the game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the Auto Story has to know of a room to walk through it: the floor, the
 *  walls, the ways out, the people and where the camera is. None of this is in
 *  AIPlaysAll: it is read from the player's own disc (OrreDisc,
 *  AIPlaysAll_PokemonOrreDisc.h), and the ways are worked out from it (OrreRoute,
 *  AIPlaysAll_PokemonOrreRoute.h), as the generator of the FireRed Auto Story
 *  does from the maps of the decompilation.
 *
 *  The game's own numbers: x is east, y is up, z is south, a small house is
 *  about 80 wide, and the player stops 4 from a wall. Angles are degrees: 0
 *  looks to +z, 90 to +x.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonOrreWorld_H
#define PokemonAutomation_AIPlaysAll_PokemonOrreWorld_H

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace AIPlaysAll{


struct OrrePoint{
    float x = 0;
    float y = 0;
    float z = 0;
};

struct OrreTriangle{
    std::array<OrrePoint, 3> corners;
    OrrePoint normal;
    //  Of a way out and of something to look at: which event. 0 of the others.
    uint16_t event = 0;
};

//  A part of a room that the game can switch off, or move (a lift, a crate).
struct OrreRoomPart{
    //  It is not always there, or not always at the same place: a door, a lift, a
    //  crate. Its triangles are where it is when nobody touched it.
    bool moves = false;
    std::vector<OrreTriangle> floor;
    std::vector<OrreTriangle> walls;
    //  Something happens when the player walks through them: a way out, a door.
    std::vector<OrreTriangle> passages;
    //  Something happens when the player presses A in front of them: a sign, a PC.
    std::vector<OrreTriangle> things;
};

//  Where the player stands after coming in.
struct OrreEntry{
    OrrePoint at;
    float facing = 0;
};

struct OrrePerson{
    //  Its place in the list of the room: "#3" in the story. An item is not in that
    //  list: those have ORRE_FIRST_ITEM_INDEX (OrreDisc) and up.
    int index = 0;
    //  As the text box calls him ("DUKING"), in the language of the disc. Can be
    //  empty, or a kind of person ("CIPHER PEON").
    std::string name;
    OrrePoint at;
    float facing = 0;
    //  How thick he is.
    float radius = 4;
    //  He walks around, and is somewhere else every time.
    bool wanders = false;
    //  Behind a counter: he talks across it.
    bool over_a_counter = false;
    //  A ball or a box with something in it, not a person.
    bool is_item = false;
    //  Pressing A does nothing.
    bool silent = false;
};

//  What one of the events of a room does.
struct OrreEvent{
    enum class Kind{
        PASSAGE,        //  Walk through it.
        DOOR,           //  Walk into it: it opens.
        THING,          //  Press A in front of it.
    };
    uint16_t id = 0;
    Kind kind = Kind::PASSAGE;
    //  A way out: the room it leads to (its own name, "M1_out"), and which entry
    //  of that. Empty: it does not lead out, or the disc does not say where to.
    //  With an entry of -1 he comes out of a lift there, not at an entry.
    std::string to;
    int entry = -1;
    //  It opens the PC.
    bool pc = false;
};

//  The camera: how it looks at the player when he is near "at".
struct OrreCamera{
    OrrePoint at;
    float distance = 0;
    float height = 0;
    //  Degrees around the player: at 0 it is south of him (+z) and looks to the
    //  north, at 90 it is east of him (+x) and looks to the west.
    float turn = 0;
};

struct OrreRoom{
    //  Its own name in the game: "S1_out", "M1_pc_1F".
    std::string name;
    uint32_t id = 0;
    std::vector<OrreRoomPart> parts;
    std::vector<OrreEntry> entries;
    std::vector<OrrePerson> people;
    std::vector<OrreEvent> events;
    std::vector<OrreCamera> cameras;
};



}
}
#endif
