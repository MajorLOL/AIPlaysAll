/*  Serial Connection
 * 
 *  From: https://github.com/PokemonAutomation/
 * 
 */

#ifndef PokemonAutomation_SerialConnection_H
#define PokemonAutomation_SerialConnection_H

#include <stdint.h>
#include <string>

namespace PokemonAutomation{

//  AIPlaysAll: why a serial port does not open and what to do about it, in
//  plain words, with the number of the system for support ("Error = 5" alone
//  told nobody that another program has the port). Lines end with "\n".
//  They only make the text, on every system, so they are tested without a port.

//  Windows: "error" is GetLastError().
std::string serial_open_error_windows(const std::string& port, uint32_t error);
//  Linux and macOS: "error" is errno; "group" is the group that may use the
//  port (empty: not known).
std::string serial_open_error_posix(const std::string& port, int error, const std::string& group);

}

#ifdef _WIN32
#include "SerialConnectionWinAPI.h"
#else
#include "SerialConnectionPOSIX.h"
#endif

#endif
