/*  AIPlaysAll AI Plays: what the program knows of one game by itself
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  An emulator lets the program read the memory of the game that runs. Of a few
 *  games the program knows what is where: which map the player is on and where,
 *  the team, what the enemies on the screen are. A GameExpert says that to the
 *  AI in a line after each action, and brings tools of its own that do in one
 *  call what would take the AI many ("walk_to"). It only reads: nothing is
 *  ever written into the game.
 *
 *  What is known of the games are facts (addresses, numbers, names) from the
 *  public disassemblies; no code and no text of a game.
 *
 *  A game expert is made for the game in the cartridge (its header), whatever
 *  the page of the program says it is. Some games on a console have one too,
 *  that goes without memory and brings tools ("drop_at", or the routines of the
 *  game's other programs: ClaudePlays_ScarletViolet.h, ClaudePlays_SwordShield.h
 *  and the others of the Pokemon games).
 *
 *  No Qt in this header.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_Expert_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_Expert_H

#include <stddef.h>
#include <stdint.h>
#include <memory>
#include <string>
#include <vector>
#include "ClaudePlays_Engine.h"
#include "ClaudePlays_Games.h"

namespace PokemonAutomation{

class UnitTestDatabase;

namespace AIPlaysAll{
namespace ClaudePlays{

class PlayConsole;


//  The memory of the game that runs. Both throw a ConnectionException when the
//  emulator is gone.
class GameBus{
public:
    virtual ~GameBus() = default;
    //  "bytes" bytes from "address", as the game sees them at this moment. On a
    //  Game Boy 0x0000 to 0xffff; of a part with banks: the bank that is in.
    virtual std::vector<uint8_t> read(uint32_t address, size_t bytes) = 0;
    //  The Game Boy: the same of a bank by its number, whichever is in: of the
    //  ROM (0x4000 to 0x7fff), the work RAM of a Color game (0xd000 to 0xdfff)
    //  or the save RAM (0xa000 to 0xbfff). Empty: this emulator cannot (mGBA
    //  itself, with a bridge.lua of before 0.4).
    virtual std::vector<uint8_t> read_bank(uint16_t bank, uint16_t address, size_t bytes) = 0;

    uint8_t read8(uint32_t address);
    //  The low byte first, as the Game Boy and the Game Boy Advance have it.
    uint16_t read16(uint32_t address);
};


//  What the header of a cartridge says it is.
struct CartridgeHeader{
    bool game_boy = false;
    //  "POKEMON RED", without the zeros and spaces after it. (Of a Game Boy
    //  Color game without the four letters of its code.)
    std::string title;
    //  "AAUE", "BPRE"; empty: it has none.
    std::string code;
    //  The number of the edition: 0, or 1 for "1.1".
    uint8_t version = 0;
    //  0x00: a game for Japan.
    uint8_t destination = 0;
    //  The checksum of the whole game in the header (Game Boy), to tell a
    //  translation or a hack from the game itself.
    uint16_t checksum = 0;
};
CartridgeHeader read_cartridge_header(GameBus& bus);


//  What the program knows of one game.
class GameExpert{
public:
    virtual ~GameExpert() = default;

    //  "Pokemon Red (from its memory)", for the log.
    virtual std::string name() const = 0;
    //  What the AI is told of it: what the line after each action says, and
    //  what the game is about where the AI would not know. Comes after the
    //  controls. A few sentences, never more than a page.
    virtual std::string instructions() const = 0;
    //  The tools it brings (their names: not one of any_game_tools(), note or
    //  done).
    virtual std::vector<PlayTool> tools() const{ return {}; }

    //  How the game stands, for after each action: one line, or a few short
    //  ones. It is sent again and again, so only what matters now. Empty:
    //  nothing can be said (the title screen, a scene that loads: numbers that
    //  make no sense are never told).
    virtual std::string sees() = 0;
    //  What is advised as it stands ("the team is weak: heal first"), for a
    //  conversation that starts over. Empty: nothing.
    virtual std::string advice(){ return ""; }

    //  Runs one of tools(). The game stands still when it is called and goes on
    //  as soon as something is pressed. Every wait goes through the console.
    //  What cannot be done is an error result that says why, not an exception.
    virtual PlayResult run(const PlayCall& call, PlayConsole& console){
        (void)call;
        (void)console;
        return PlayResult();
    }
    //  The player had the controller: what was remembered of the place and the
    //  way there no longer counts.
    virtual void player_played(){}
};


//  The expert for the game in the emulator, or null: the program does not know
//  this game (or not this edition of it). It keeps "bus", which has to outlive
//  it.
std::unique_ptr<GameExpert> make_game_expert(GameBus& bus, const CartridgeHeader& header);

//  The expert for a game on a console, whose memory nobody can read: it only
//  brings tools (sees() stays empty). Null: none.
std::unique_ptr<GameExpert> make_screen_expert(GameId game);


//  Memory of a made-up game, for the tests: 64 kB, and the banks that were set.
class MadeUpBus : public GameBus{
public:
    MadeUpBus() : m_bytes(0x10000, 0){}

    virtual std::vector<uint8_t> read(uint32_t address, size_t bytes) override;
    virtual std::vector<uint8_t> read_bank(uint16_t bank, uint16_t address, size_t bytes) override;

    void set8(uint32_t address, uint8_t value);
    void set16(uint32_t address, uint16_t value);
    void set(uint32_t address, const std::vector<uint8_t>& bytes);
    void set_bank(uint16_t bank, uint16_t address, const std::vector<uint8_t>& bytes);

private:
    struct Bank{
        uint16_t bank;
        uint16_t address;
        std::vector<uint8_t> bytes;
    };
    std::vector<uint8_t> m_bytes;
    std::vector<Bank> m_banks;
};


void add_tests_Expert(UnitTestDatabase& database);


}
}
}
#endif
