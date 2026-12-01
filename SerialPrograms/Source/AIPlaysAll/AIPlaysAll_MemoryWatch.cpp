/*  AIPlaysAll Memory Watch
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cstdio>
#include <memory>
#include <QCoreApplication>
#include <QTimer>
#include "Common/Cpp/MemoryUtilization/MemoryUtilization.h"
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_MemoryWatch.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

constexpr int WATCH_INTERVAL_MS = 10 * 60 * 1000;
//  The first hour is not the measure: the program loads its resources and
//  the camera, the programs fill their caches.
constexpr size_t WARM_UP_SAMPLES = 6;

std::string megabytes(size_t bytes){
    return std::to_string((bytes + (1 << 19)) >> 20) + " MB";
}
std::string gigabytes(size_t bytes){
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.1f", (double)bytes / (1024.0 * 1024.0 * 1024.0));
    return buffer;
}

}


bool memory_keeps_growing(
    const std::vector<size_t>& samples,
    size_t grow_bytes,
    size_t rising
){
    if (samples.size() <= WARM_UP_SAMPLES + rising){
        return false;
    }
    const size_t lowest = *std::min_element(samples.begin() + WARM_UP_SAMPLES, samples.end());
    const size_t last = samples.back();
    if (last <= lowest || last - lowest <= grow_bytes){
        return false;
    }
    for (size_t c = samples.size() - rising; c < samples.size(); c++){
        if (samples[c] <= samples[c - 1]){
            return false;
        }
    }
    return true;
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
    static bool started = false;
    if (started || is_test_run()){
        return;
    }
    started = true;

    struct State{
        std::vector<size_t> samples;
        bool warned = false;
    };
    std::shared_ptr<State> state = std::make_shared<State>();

    auto sample = [state]{
        const MemoryUsage usage = process_memory_usage();
        Logger& logger = global_logger_tagged();
        logger.log(memory_log_line(
            usage.process_physical_memory, usage.process_virtual_memory,
            usage.total_used_system_memory, usage.total_system_memory
        ));
        //  Two days of samples is plenty for the rule.
        if (state->samples.size() >= 6 * 48){
            state->samples.erase(state->samples.begin() + WARM_UP_SAMPLES);
        }
        state->samples.push_back(usage.process_virtual_memory);
        if (!state->warned && memory_keeps_growing(state->samples)){
            state->warned = true;
            const size_t hours = state->samples.size() / 6;
            logger.log(
                "Memory: the program keeps on growing (now " + megabytes(state->samples.back()) +
                " committed, after about " + std::to_string(hours) + " hours). If the video is shown with "
                "Settings > Video Pipeline Backend = \"Qt6: QQuickWidget\", try \"Qt6: QVideoSink\" there "
                "and update the driver of the graphics card. A restart of the program gives the memory back.",
                COLOR_RED
            );
        }
    };
    sample();

    QTimer* timer = new QTimer(QCoreApplication::instance());
    timer->setInterval(WATCH_INTERVAL_MS);
    QObject::connect(timer, &QTimer::timeout, timer, sample);
    timer->start();
}


}
}
