/*  AIPlaysAll AI Plays: The Legend of Zelda: Link's Awakening in an emulator
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Reads from the game's memory which room Link is in and what lies in it,
 *  what comes toward him, what he has, and the text of the box that is open;
 *  says where the story goes on; and walks: to a tile of the room, out of a
 *  side of it, or through the rooms of the overworld to another one.
 *
 *  Facts of the game (addresses, rooms, doors) are from the public disassembly
 *  of the Color edition (DX). The first edition has the same addresses for all
 *  that is documented of both; the rest is only used where the memory looks
 *  right.
 *
 *  No Qt in this header.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_LinksAwakening_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_LinksAwakening_H

#include <stddef.h>
#include <stdint.h>
#include <memory>
#include <string>
#include <vector>
#include "../ClaudePlays_Expert.h"

namespace PokemonAutomation{

class UnitTestDatabase;

namespace AIPlaysAll{
namespace ClaudePlays{


//  Null: another game, or an edition the program does not know.
std::unique_ptr<GameExpert> make_links_awakening_expert(GameBus& bus, const CartridgeHeader& header);


//  The tables (ClaudePlays_LinksAwakening_Data.cpp).
namespace LinksAwakening{

extern const uint8_t GROUND[3][256];
extern const char* const BORDERS[2][256];

struct Door{
    uint8_t room;
    int x;
    int y;
    //  What is behind it.
    uint8_t map;
    uint8_t inside;
    //  The letter of the ground before it, as in BORDERS.
    char bare;
    char sword;
};
extern const Door DOORS[];
extern const size_t DOOR_COUNT;

struct Hop{
    bool sword;
    uint8_t room;
    int x;
    int y;
    char ground;
    uint8_t to;
    char lands;
};
extern const Hop HOPS[];
extern const size_t HOP_COUNT;

struct Thing{
    uint8_t kind;
    const char* name;
};
extern const Thing THINGS[];
extern const size_t THING_COUNT;

//  "F2", or the number of a room by its name: -1 if it is none.
int room_number(const std::string& text);
std::string room_name(int room);

//  The way over the overworld from a room, and the ground there the player
//  stands on, to a room: the rooms to pass one after another. Empty: none on
//  foot. "letter" 0: any ground of the room.
struct RoomStep{
    int room = 0;
    char ground = 0;
    //  How it is left: "UP", "DOWN", "LEFT", "RIGHT"; or "HOP".
    std::string way;
};
std::vector<RoomStep> room_way(int from, char ground, int to, char wanted, bool sword);

}


void add_tests_LinksAwakening(UnitTestDatabase& database);


}
}
}
#endif
