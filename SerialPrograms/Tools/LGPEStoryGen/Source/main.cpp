/*  LGPE Story Generator: command line
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See ../README.md.
 *
 */

#include <cstdio>
#include <exception>
#include <stdexcept>
#include <string>
#include <vector>
#include "Generate.h"
#include "Measure.h"
#include "Spec.h"

using namespace PokemonAutomation::LGPEStoryGen;

namespace{

int usage(){
    std::fprintf(stderr,
        "Usage:\n"
        "  lgpe_storygen generate --data <Data> --out <dir>\n"
        "      Checks the story and writes PokemonLGPE_AutoStoryData.h and\n"
        "      LGPE-AUTOSTORY.md (the guide of docs/).\n"
        "  lgpe_storygen measure --frames <folder> --out <walks.txt> [--only NAME]\n"
        "      Measures the walks of Source/Spec.cpp on the pictures of a recording.\n"
    );
    return 2;
}

int measure_walks(const std::string& frames_path, const std::string& out, const std::string& only){
    Frames frames(frames_path);
    std::vector<MeasuredWalk> walks;
    std::vector<std::string> report;
    bool failed = false;
    for (const WalkSource& source : WALK_SOURCES){
        if (!only.empty() && only != source.name){
            continue;
        }
        try{
            MeasuredWalk walk = measure(source.name, frames, source.seconds, report);
            const Place& end = walk.places.back();
            std::printf("%-34s %3zu places, ends %6.1f right, %6.1f up\n",
                source.name, walk.places.size(), end.x / 100., end.y / 100.);
            walks.push_back(std::move(walk));
        }catch (const std::runtime_error& e){
            report.emplace_back(e.what());
            failed = true;
        }
    }
    for (const std::string& line : report){
        std::printf("  %s\n", line.c_str());
    }
    if (failed){
        return 1;
    }
    write_walks(out, walks);
    return 0;
}

}

int main(int argc, char** argv){
    std::string command = argc > 1 ? argv[1] : "";
    std::string data, frames, out, only;
    for (int i = 2; i + 1 < argc; i += 2){
        const std::string name = argv[i];
        std::string* value = name == "--data" ? &data
            : name == "--frames" ? &frames
            : name == "--out" ? &out
            : name == "--only" ? &only : nullptr;
        if (value == nullptr){
            return usage();
        }
        *value = argv[i + 1];
    }
    try{
        if (command == "generate" && !data.empty() && !out.empty()){
            return generate(read_walks(data + "/walks.txt"), data + "/guide.md", out);
        }
        if (command == "measure" && !frames.empty() && !out.empty()){
            return measure_walks(frames, out, only);
        }
    }catch (const std::exception& e){
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
    return usage();
}
