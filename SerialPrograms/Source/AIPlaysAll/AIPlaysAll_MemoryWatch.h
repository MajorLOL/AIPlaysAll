/*  AIPlaysAll Memory Watch
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A safety net for long runs (a Twitch stream, a program of two days): every
 *  10 minutes the log gets the memory of the program and of the PC. When the
 *  program's memory keeps on growing, the log says so once (in red), with
 *  what to try. A leak like the one in Pokemon Automation's "99% Memory
 *  Usage" report (the video display of the QQuickWidget backend, two days to
 *  fill the PC) is then seen after a few hours instead of when the PC is full.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_MemoryWatch_H
#define PokemonAutomation_AIPlaysAll_MemoryWatch_H

#include <cstddef>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace AIPlaysAll{


//  Starts the clock of the memory watch (on the GUI thread, once; again does
//  nothing). Not in the tests.
void start_memory_watch();


//  The rule of the warning, apart from the clock, so that it can be tested.
//  "samples" are the program's committed memory in bytes, one per 10
//  minutes, the first one (the start) included.
//  True: warn. That is when the last sample is more than "grow_bytes" above
//  the lowest one after the first hour, and each of the last "rising"
//  samples is higher than the one before it.
bool memory_keeps_growing(
    const std::vector<size_t>& samples,
    size_t grow_bytes = (size_t)1536 << 20,
    size_t rising = 3
);

//  The line for the log, e.g. "Memory: program 812 MB (committed 1034 MB),
//  PC 9.5 of 16.0 GB in use (59%)".
std::string memory_log_line(
    size_t process_physical, size_t process_committed,
    size_t system_used, size_t system_total
);


}
}
#endif
