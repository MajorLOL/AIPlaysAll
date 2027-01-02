/*  Sinnoh Story Generator: the floors of Platinum's Distortion World
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  No script moves the player there: native code does, from tables of its own.
 *  They are read from the decompilation each time, like all other data: the
 *  floors that stand upright or upside down, the lifts, the platforms that
 *  carry the player, and the people and boulders with what they wait for.
 *  How they work is in World_Distortion.cpp.
 *
 *  All tiles here count for the whole world: every floor lies somewhere in it,
 *  so its own file starts at Floor::x and Floor::z, and Floor::y higher.
 *
 */

#ifndef PokemonAutomation_SinnohStoryGen_DistortionWorld_H
#define PokemonAutomation_SinnohStoryGen_DistortionWorld_H

#include "Assembler.h"
#include "Decomp.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace SinnohStoryGen{


class DistortionWorld{
public:
    //  On which side the player's feet are, as the game counts it. Ground: the
    //  usual floor of the map.
    enum Face : int{ Floor = 0, WestWall = 1, EastWall = 2, Ceiling = 3, Ground = 4 };
    //  Where a press of the D-pad leads to there.
    static void step(Face face, Dir dir, int& x, int& y, int& z);

    //  A box of tiles, with its last ones.
    struct Box{
        int x = 0, y = 0, z = 0;
        int more_x = 0, more_y = 0, more_z = 0;

        bool has(int at_x, int at_y, int at_z) const{
            return
                at_x >= x && at_x <= x + more_x && at_y >= y && at_y <= y + more_y &&
                at_z >= z && at_z <= z + more_z;
        }
    };
    //  Floats in the air, with tiles of its own.
    struct Platform{
        Face face = Floor;
        Box box;
        int row = 0;
        std::vector<uint16_t> tiles;

        //  0x8000: a wall, and the low byte: what kind of tile.
        uint16_t tile(int x, int y, int z) const;
    };
    //  Where a press of the D-pad makes the player hop onto another side.
    struct Hop{
        Dir dir = Dir::North;
        Box box;
        int dx = 0, dy = 0, dz = 0;
        int platform = -1;              //  -1: to the ground
        Dir facing = Dir::North;        //  After it
    };

    //  What something waits for.
    enum class When{
        Always, PuzzleNot, Puzzle, ProgressIs, ProgressUpTo, ProgressFrom, OnlyByScript, ShadowNotSeen, CyrusIs,
    };
    struct Command{
        enum Kind{ Show, StartScript, SetProgress, AddObject, RemoveObject, SetPuzzle, ClearPuzzle, SetShadow, Ride, Jump, Cascade };
        Kind kind = Show;
        int value = 0;                  //  The script, the flag, the object...
        int map = 0;                    //  AddObject
        int dx = 0, dy = 0, dz = 0;     //  Ride, Cascade
        Dir dir = Dir::North;           //  Jump
        bool carries = false;           //  Ride: with the player on it
    };
    struct Event{
        int x = 0, y = 0, z = 0;
        When when = When::Always;
        int value = 0;
        std::vector<Command> commands;
    };
    struct Thing{
        ObjectEvent event;
        When when = When::Always;
        int value = 0;
    };
    //  Goes to the next floor as soon as the player stands on it.
    struct Lift{
        int index = 0;
        int x = 0, y = 0, z = 0;
        bool down = true;
        int path = 0;
        int flag = -1;                  //  Only there while this flag of the lifts is set
    };
    struct Path{
        int dx = 0, dy = 0, dz = 0;
        int next = -1;
        int set = -1, clear = -1;
    };
    struct FloorMap{
        int map = 0;
        int above = -1, below = -1;     //  The maps next to it
        int x = 0, y = 0, z = 0;        //  Where its own file starts
        std::vector<Platform> platforms;
        std::vector<Hop> hops;
        std::vector<Event> events;
        std::vector<Thing> things;
        std::vector<Lift> lifts;
    };
    //  A tile where a boulder falls down a hole. flag: of the puzzle, or NO_PIT or WRONG_PIT.
    struct Pit{
        int map = 0;
        int x = 0, z = 0;
        int flag = 0;
    };
    enum : int{ NO_PIT = -1, WRONG_PIT = -2 };

    DistortionWorld(const std::string& root, const Constants& constants);

    //  Null: no map of this world.
    const FloorMap* floor(int map) const;
    const Path& path(int index) const{ return m_paths.at(index); }
    const std::vector<Pit>& pits() const{ return m_pits; }
    //  The fall down the water, from floor B4F and back up.
    const Command& cascade_down() const{ return m_cascade_down; }
    const Command& cascade_up() const{ return m_cascade_up; }
    //  A number of the native code ("B7F_TELEPORT_TILE_X").
    int constant(const std::string& name) const;

private:
    void read_floors(const std::string& root);

private:
    const Constants& m_constants;
    Constants m_own;
    std::map<int, FloorMap> m_floors;
    std::map<int, Path> m_paths;
    std::vector<Pit> m_pits;
    Command m_cascade_down;
    Command m_cascade_up;
};


}
}
#endif
