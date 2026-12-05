/*  AIPlaysAll Memory Watch
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cstdio>
#include "AIPlaysAll_RunHealth.h"
#include "AIPlaysAll_MemoryWatch.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

std::string megabytes(size_t bytes){
    return std::to_string((bytes + (1 << 19)) >> 20) + " MB";
}
std::string gigabytes(size_t bytes){
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.1f", (double)bytes / (1024.0 * 1024.0 * 1024.0));
    return buffer;
}

}


std::string memory_log_line(
    size_t process_physical, size_t process_committed,
    size_t system_used, size_t system_total
){
    std::string line = "Memory: program " + megabytes(process_physical) +
        " (committed " + megabytes(process_committed) + ")";
    if (system_total > 0){
        line += ", PC " + gigabytes(system_used) + " of " + gigabytes(system_total) +
            " GB in use (" + std::to_string(system_used * 100 / system_total) + "%)";
    }
    return line;
}


void start_memory_watch(){
    //  The memory, and the rest of the run health, every 10 seconds in a
    //  thread of its own; a line in the log every 10 minutes.
    start_run_health();
}


}
}
