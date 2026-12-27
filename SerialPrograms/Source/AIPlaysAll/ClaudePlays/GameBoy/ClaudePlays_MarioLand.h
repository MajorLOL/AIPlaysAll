/*  AIPlaysAll AI Plays: Super Mario Land in an emulator
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Reads from the game's memory where Mario is, what comes toward him and
 *  what the ground ahead looks like, and works out where a jump ends: the game
 *  moves Mario by whole pixels a frame, by a short table of heights, so a jump
 *  can be tried in the program before it is made in the game. On that rest the
 *  tools "jumps" (where each jump from here lands), "moves" (buttons for an
 *  exact number of frames, also only as a try) and "go_right" (the program
 *  looks for a way over the next tiles and takes it).
 *
 *  Facts of the game (addresses, how it moves) are from its public
 *  disassembly.
 *
 *  No Qt in this header.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_MarioLand_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_MarioLand_H

#include <stdint.h>
#include <array>
#include <memory>
#include <string>
#include <vector>
#include "../ClaudePlays_Expert.h"

namespace PokemonAutomation{

class UnitTestDatabase;

namespace AIPlaysAll{
namespace ClaudePlays{


//  Null: another game, or an edition the program does not know.
std::unique_ptr<GameExpert> make_mario_land_expert(GameBus& bus, const CartridgeHeader& header);


namespace MarioLand{

//  A column of a level: 16 tiles from the top.
using Column = std::array<uint8_t, 16>;
const uint8_t BLANK = 0x2c;

//  The columns of a level as the game keeps them in the bank of its world
//  ("bank": the 16 kB from 0x4000). "level": 0 is 1-1, 11 is 4-3. Empty: that
//  is not how a level looks (another game).
std::vector<Column> read_level(const std::vector<uint8_t>& bank, int level);

//  How far Mario moves in a jump, frame by frame, and what stops him: the game
//  in small. Public for the tests.
struct Pad{
    bool right = false;
    bool left = false;
    bool down = false;
    bool a = false;
    bool b = false;
};
struct Foe{
    int kind = 0;
    //  In pixels of the level; "y" as the game has it (of its lowest tile).
    int x = 0;
    int y = 0;
    //  In tiles.
    int width = 1;
    int height = 1;
    //  Mario can stand on it, and it does nothing to him.
    bool platform = false;
    //  A jump on it beats it.
    bool stomp = false;
    //  Its touch hurts.
    bool harm = false;
    int speed_x = 0;
    int speed_y = 0;
    bool right = false;
    bool down = false;
    //  It moves once in "delay" + 1 frames.
    int delay = 0;
    int waited = 0;
    uint8_t flags = 0;
};
class Tiles{
public:
    //  The game's column number of the first one that is known.
    int first = 0;
    std::vector<Column> columns;
    //  The level ends behind the last one. (Else that is only where the
    //  picture's drawing has got to, and nobody knows what comes.)
    bool whole = false;
    //  1 to 4: which tiles can be passed from below differs.
    int world = 1;

    bool knows(int column) const{ return column >= first && column < first + (int)columns.size(); }
    //  "row": 0 to 17 on the screen, of which 0 and 1 are the numbers at the top.
    uint8_t at(int column, int row) const;
    //  Mario can stand on it.
    bool holds(int column, int row) const;
    //  It stops Mario from the side and from below too.
    bool solid(int column, int row) const;
    int end() const{ return first + (int)columns.size(); }
};
struct Moving{
    const Tiles* tiles = nullptr;
    std::vector<Foe> foes;
    //  In pixels of the level.
    int x = 0;
    int y = 0;
    //  Where he is on the screen: the picture only follows to the right.
    int screen_x = 0;
    bool follows = true;
    int jump = 0;           //  0: on the ground or falling, 1: up, 2: down.
    int height_index = 0;   //  In the table of heights.
    bool ground = true;
    int momentum = 0;
    int direction = 0;      //  0x10: right, 0x20: left, 1: turning.
    int pace = 0;           //  2: walks, 4: runs.
    int half = 0;
    bool tall = false;
    bool safe = false;      //  The star.
    bool a_before = false;

    int frames = 0;
    int stomped = 0;
    int coins = 0;
    bool hurt = false;
    bool dead = false;
    bool won = false;
    //  He left the columns that are known.
    bool lost = false;
    //  He passed an enemy so closely that a frame more or less is a touch.
    bool close = false;

    //  One frame.
    void step(const Pad& pad);
    //  He stands: on tiles or on a platform.
    bool stands() const{ return ground && jump == 0; }
};

}


void add_tests_MarioLand(UnitTestDatabase& database);


}
}
}
#endif
