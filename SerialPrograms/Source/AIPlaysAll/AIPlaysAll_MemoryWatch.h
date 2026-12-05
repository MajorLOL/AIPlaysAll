/*  AIPlaysAll Memory Watch
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A safety net for long runs (a Twitch stream, a program of two days): every
 *  10 minutes the log gets the memory of the program and of the PC. When the
 *  program's memory keeps on growing, the log says so, with what to try. A
 *  leak like the one in Pokemon Automation's "99% Memory Usage" report (the
 *  video display of the QQuickWidget backend, two days to fill the PC) is
 *  then seen within the hour instead of when the PC is full.
 *
 *  Since 5 Dec 2026 this is part of the run health (AIPlaysAll_RunHealth.h),
 *  which also measures the processor, threads, handles, disk and frames.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_MemoryWatch_H
#define PokemonAutomation_AIPlaysAll_MemoryWatch_H

#include <cstddef>
#include <string>

namespace PokemonAutomation{
namespace AIPlaysAll{


//  Starts the run health (start_run_health(): once; again does nothing).
//  Not in the tests.
void start_memory_watch();

//  The line for the log, e.g. "Memory: program 812 MB (committed 1034 MB),
//  PC 9.5 of 16.0 GB in use (59%)".
std::string memory_log_line(
    size_t process_physical, size_t process_committed,
    size_t system_used, size_t system_total
);


}
}
#endif
