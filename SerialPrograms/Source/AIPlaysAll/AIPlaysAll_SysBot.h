/*  AIPlaysAll: reading the memory of a modded Switch with sys-botbase
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Only for a Switch with custom firmware that runs sys-botbase 3
 *  (https://github.com/PokemonAutomation/sys-botbase-cpp, a separate project,
 *  GPL-3.0).
 *  Without one, nothing here is used: every program still works from the
 *  picture of the capture card.
 *
 *  sys-botbase listens on TCP port 6000: one command per line, one line
 *  back. Version 3 serves one connection at a time: a second one is taken by
 *  the network but gets no answer until the first one is gone.
 *
 *  This is the short connection the programs that read the game's memory share
 *  (the Legends: Arceus seed finder, the box readers of Scarlet and Violet and
 *  of Legends: Z-A, the RNG monitor of Sword/Shield). Only memory is read:
 *  nothing is written and nothing is pressed.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_SysBot_H
#define PokemonAutomation_AIPlaysAll_SysBot_H

#include <stddef.h>
#include <stdint.h>
#include <memory>
#include <string>
#include <vector>

namespace PokemonAutomation{
    class Logger;
    class CancellableScope;
namespace AIPlaysAll{
namespace SysBot{


//  "192.168.1.90:6000" or "192.168.1.90" (port 6000).
bool split_address(const std::string& text, std::string& host, uint16_t& port);

//  The bytes of a hex reply of sys-botbase ("0A1B..."); false if it is not
//  hex or has an odd length.
bool parse_hex_reply(const std::string& line, std::vector<uint8_t>& bytes);

//  "typed" when it is not empty, otherwise the address of the modded Switch
//  that the setup keeps (SYSBOT_HOST). Throws UserSetupError, with what to
//  do, when there is none or it is no address. "field" is the name of the
//  option the address can be typed in.
void resolve_address(
    Logger& logger, const std::string& typed, const std::string& field,
    std::string& host, uint16_t& port
);

//  A pointer as sys-botbase's "pointerAll" takes it: the first jump is from
//  the start of the game's code (main); the 8 bytes there are read, the next
//  jump is added to them and read again, and so on; the last jump is only
//  added. "[[[main+A]+B]+C]" is {A, B, C, 0}; "[[main+A]+B]+C" is {A, B, C}.
using PointerChain = std::vector<uint64_t>;

std::string hex(uint64_t value, int digits = 1);


//  One connection. Throws UserSetupError when there is no answer at all, and
//  OperationFailedException when an answer does not fit.
class Connection{
public:
    Connection(Logger& logger, CancellableScope& scope);
    ~Connection();

    void connect(const std::string& host, uint16_t port);

    //  A command, a line back (trimmed).
    std::string ask(const std::string& command, int timeout_ms = 5000);

    //  "getTitleID", upper case; empty when no game runs.
    std::string title_id();
    //  "game version" ("4.0.0").
    std::string game_version();

    //  "peek": from the start of the game's heap (where SysBot.NET's
    //  offsets for Sword/Shield point).
    std::vector<uint8_t> peek_heap(uint64_t offset, size_t bytes);
    std::vector<uint8_t> peek_main(uint64_t offset, size_t bytes);
    std::vector<uint8_t> peek_absolute(uint64_t address, size_t bytes);
    uint64_t peek_main_u64(uint64_t offset);
    uint64_t peek_absolute_u64(uint64_t address);

    //  Follows "chain" (see PointerChain) to an absolute address. Throws
    //  OperationFailedException when a step reads 0.
    uint64_t follow(const PointerChain& chain);

private:
    std::vector<uint8_t> peek(const std::string& command, size_t bytes);

private:
    struct Data;
    Logger& m_logger;
    CancellableScope& m_scope;
    std::unique_ptr<Data> m_data;
};



}
}
}
#endif
