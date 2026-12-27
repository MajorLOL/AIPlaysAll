/*  AIPlaysAll AI Plays: Metroid II: Return of Samus in an emulator
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Reads the game's memory while the AI plays Metroid II, and the map of the
 *  planet from the cartridge itself: where Samus is, her energy, missiles and
 *  equipment, what is around her, and the way to the nearest Metroid she can
 *  get to with what she has (walls, blocks to shoot, acid, doors between the
 *  areas). Tools walk that way, fight, and play moves that are exact to the
 *  frame.
 *
 *  The addresses and the format of the map are facts from the community's
 *  disassembly of the game (CREDITS.md); the code and the texts are this
 *  program's own. The map itself is not in this program: it is read from the
 *  user's cartridge while it plays.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_Metroid2_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_Metroid2_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "../ClaudePlays_Expert.h"

namespace PokemonAutomation{

class UnitTestDatabase;

namespace AIPlaysAll{
namespace ClaudePlays{


//  Null: another game, or an edition the program does not know.
std::unique_ptr<GameExpert> make_metroid2_expert(GameBus& bus, const CartridgeHeader& header);


namespace Metroid2{

//  A block of 16x16 pixels of the planet: seven maps ("banks" 9 to 15) of
//  16x16 screens, each of 16x16 blocks.
struct Place{
    int bank = 0;
    int x = 0;
    int y = 0;
    bool operator==(const Place& other) const{ return bank == other.bank && x == other.x && y == other.y; }
};

enum class Block : uint8_t{ OPEN, WATER, ACID, SPIKES, PLATFORM, SHOOT, BOMB, SAVE, WALL };

struct Gear{
    bool bombs = false;
    bool high_jump = false;
    bool screw_attack = false;
    bool space_jump = false;
    bool spring_ball = false;
    bool spider_ball = false;
};

enum class Move : uint8_t{ WALK, JUMP, FALL, CLIMB, DOOR };
struct WayStep{
    Place place;
    Move move = Move::WALK;
    //  What has to go first: a block to shoot or to bomb.
    Block block = Block::OPEN;
    //  Only the ball fits there.
    bool ball = false;
    //  Samus can stand there.
    bool ground = false;
};
struct Way{
    int target = -1;
    int cost = 0;
    //  Without the place Samus is at.
    std::vector<WayStep> steps;
};

//  The planet, read from the cartridge, with the blocks of the room as the
//  memory has them now.
class World{
public:
    //  "metroids": how many are left (as the game writes it), which decides
    //  which edition of an area a door leads to.
    World(GameBus& bus, int bank, int metroids);

    Block block(const Place& place, int tileset);
    //  0: right, 1: left, 2: up, 3: down. Whether the picture stops at this
    //  side of a screen: the only way on is a door.
    bool shut(const Place& place, int side);
    //  The place next to another one, through a door if there is one. False:
    //  the end of the map.
    bool next(const Place& from, int side, int tileset, Place& to, int& to_tileset, bool& door);

    //  The ways to the targets that can be reached, nearest first. "reach": so
    //  many blocks away from it is near enough.
    std::vector<Way> ways(const Place& from, const std::vector<Place>& targets, const Gear& gear, size_t most, int reach = 2);

private:
    struct Tileset{
        int blocks = -1;
        int collision = -1;
        int solidity = -1;
        std::array<Block, 128> kinds;
    };
    struct Door{
        bool leads = false;
        int bank = 0;
        int screen = 0;
        int tileset = 0;
    };
    GameBus& m_bus;
    int m_metroids;
    std::vector<Tileset> m_tilesets;
    //  Of seven maps with 256 screens.
    std::vector<std::vector<uint8_t>> m_screens;
    std::vector<std::vector<uint8_t>> m_scroll;
    std::vector<std::vector<uint8_t>> m_doors;

    int make_tileset(int blocks, int collision, int solidity);
    static void judge(Tileset& tileset, const std::vector<uint8_t>& tiles, const std::vector<uint8_t>& properties, int threshold);
    const std::vector<uint8_t>& screen(int bank, int number);
    Door door(int bank, int number, int tileset);
};

}


void add_tests_Metroid2(UnitTestDatabase& database);


}
}
}
#endif
