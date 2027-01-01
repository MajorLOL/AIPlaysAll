/*  Legends: Z-A Story Generator
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  See README.md.
 *
 */

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <fstream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
#include "City.h"
#include "Story.h"

using namespace PokemonAutomation;
using namespace PokemonAutomation::LZAStoryGen;


namespace{

using Options = std::map<std::string, std::string>;

const char* const HELP =
    "lza_storygen city --map <checkout of tuchandra/plza> --passages <passages.json> --out <lumiose-city.json>\n"
    "lza_storygen story --city <lumiose-city.json> --story <folder> --out <main-story.json> --guide <LZA-AUTOSTORY.md>\n"
    "lza_storygen check --city <lumiose-city.json> --story <folder>\n"
    "story and check: --prefix <main> takes the files <main>-*.json of the folder.\n";


void write_file(const std::string& path, const std::string& text){
    std::ofstream out(path, std::ios::binary);
    out << text;
    out.close();
    if (!out){
        throw std::runtime_error("Could not write " + path);
    }
}

Options read_options(int argc, char** argv, const std::vector<std::string>& known){
    Options options;
    for (int c = 2; c < argc; c += 2){
        const std::string name = argv[c];
        if (name.size() < 3 || name.compare(0, 2, "--") != 0 ||
            std::find(known.begin(), known.end(), name.substr(2)) == known.end()
        ){
            throw std::runtime_error("Unknown option " + name + "\n" + HELP);
        }
        if (c + 1 >= argc){
            throw std::runtime_error("Nothing after " + name);
        }
        options[name.substr(2)] = argv[c + 1];
    }
    return options;
}

std::string option(const Options& options, const std::string& name){
    const auto found = options.find(name);
    if (found == options.end()){
        throw std::runtime_error("Missing --" + name);
    }
    return found->second;
}

//  One value per line: a change of the map reads as the rows that changed.
std::string lines_of(const FRLGStoryGen::Json& json){
    std::string text;
    json.dump_indented(text, 1);
    text += "\n";
    return text;
}


//  "1 part", "2 parts"
std::string counted(size_t count, const std::string& what){
    return std::to_string(count) + " " + what + (count == 1 ? "" : "s");
}


int write_city(const Options& options){
    const std::string out = option(options, "out");
    const City city = read_city(option(options, "map"), option(options, "passages"));
    write_file(out, lines_of(city_json(city)));
    const auto told = std::count_if(city.ladders.begin(), city.ladders.end(), [](const City::Ladder& ladder){
        return ladder.degrees.has_value();
    });
    size_t passages = 0;
    for (const std::string& row : city.rows){
        passages += (size_t)std::count(row.begin(), row.end(), 'p');
    }
    std::printf(
        "%zu ladders (%zu with the way that the player looks), %zu lifts, %zu fly points, %zu wild zones, %zu square metres of passages.\n",
        city.ladders.size(), (size_t)told, city.holovators.size(), city.fly_points.size(), city.zones.size(), passages
    );
    return 0;
}

//  `write`: false only checks.
int read_and_write_story(const Options& options, bool write){
    const std::string out = write ? option(options, "out") : "";
    const std::string guide = write ? option(options, "guide") : "";
    const auto found = options.find("prefix");
    const std::string prefix = found == options.end() ? "main" : found->second;

    const City city = city_from_json(FRLGStoryGen::Json::parse(FRLGStoryGen::read_file(option(options, "city"))));
    Mistakes mistakes;
    std::vector<Mission> missions = read_story(option(options, "story"), prefix, mistakes);
    check_order(missions, mistakes);
    const std::vector<std::string> ways = check_ways(missions, city, mistakes);

    //  All of it is made before the first file is written.
    std::string plan;
    std::string chapters;
    if (write && mistakes.lines().empty()){
        plan = plan_text(missions, prefix);
        try{
            chapters = with_chapters(FRLGStoryGen::read_file(guide), missions, prefix);
        }catch (const std::exception& e){
            mistakes.add(guide, 0, "", e.what());
        }
    }

    size_t parts = 0;
    for (const Mission& mission : missions){
        parts += mission.parts.size();
    }
    if (!mistakes.lines().empty()){
        for (const std::string& line : mistakes.lines()){
            std::fprintf(stderr, "%s\n", line.c_str());
        }
        std::fprintf(
            stderr, "%s in %s, %s.\n", counted(mistakes.lines().size(), "mistake").c_str(),
            counted(missions.size(), "mission").c_str(), counted(parts, "part").c_str()
        );
        return 1;
    }
    if (write){
        write_file(out, plan);
        write_file(guide, chapters);
    }else{
        for (const std::string& line : ways){
            std::printf("%s.\n", line.c_str());
        }
    }
    std::printf(
        "%s, %s, %s, no mistakes.\n", counted(missions.size(), "mission").c_str(), counted(parts, "part").c_str(),
        counted(ways.size(), "way").c_str()
    );
    return 0;
}

int run(int argc, char** argv){
    const std::string command = argc > 1 ? argv[1] : "";
    if (command == "city"){
        return write_city(read_options(argc, argv, {"map", "passages", "out"}));
    }
    if (command == "story"){
        return read_and_write_story(read_options(argc, argv, {"city", "story", "prefix", "out", "guide"}), true);
    }
    if (command == "check"){
        return read_and_write_story(read_options(argc, argv, {"city", "story", "prefix"}), false);
    }
    std::printf("%s", HELP);
    return command.empty() ? 0 : 2;
}

} // namespace


int main(int argc, char** argv){
    try{
        return run(argc, argv);
    }catch (const std::exception& e){
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
}
