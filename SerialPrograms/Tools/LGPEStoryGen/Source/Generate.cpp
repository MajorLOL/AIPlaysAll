/*  LGPE Story Generator: checks the story and writes it
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include "Generate.h"
#include "Spec.h"

namespace PokemonAutomation{
namespace LGPEStoryGen{

namespace{


using Walks = std::map<std::string, const MeasuredWalk*>;

std::string number(double value){
    char text[32];
    std::snprintf(text, sizeof(text), "%.1f", value);
    return text;
}
double length_of(const MeasuredWalk& walk){
    double ret = 0;
    for (size_t i = 1; i < walk.places.size(); i++){
        ret += std::hypot(
            walk.places[i].x - walk.places[i - 1].x,
            walk.places[i].y - walk.places[i - 1].y
        );
    }
    return ret / 100;
}


//  What the program relies on.
std::vector<std::string> faults_of(const std::vector<MeasuredWalk>& list, const Walks& walks){
    std::vector<std::string> faults;
    static const std::set<std::string> TYPES{"NEW_GAME", "WALK", "SCENE", "SCENE_CATCH", "OPTIONS", "CATCH", "TRAIN", "KINDS", "LESSON", "LIFT", "FLY", "SHOP", "HEAL", "PUSH", "ITEMS", "THE_END"};
    static const std::set<std::string> ENDS{"STAND", "DOOR", "TALK", "SCENE"};

    for (const MeasuredWalk& walk : list){
        if (walk.places.size() < 2){
            faults.emplace_back(walk.name + ": fewer than two places");
            continue;
        }
        for (size_t i = 0; i < walk.places.size(); i++){
            if (walk.places[i].view.size() != GroundView::TEXT_LENGTH){
                faults.emplace_back(walk.name + ": place " + std::to_string(i) + " has no view");
                break;
            }
            if (i == 0){
                continue;
            }
            //  The program has to see the next place from this one: it moves on
            //  by what it sees.
            const Place& here = walk.places[i - 1];
            const Place& next = walk.places[i];
            const double x = (next.x - here.x) / 100.;
            const double y = (next.y - here.y) / 100.;
            if (std::hypot(x, y) > 2.6){
                faults.emplace_back(walk.name + ": from place " + std::to_string(i - 1) + " to the next is "
                    + number(std::hypot(x, y)) + " tiles");
            }
        }
    }

    std::set<std::string> ids;
    std::set<std::string> used;
    std::string last_id;
    for (const Chapter& chapter : STORY){
        for (const Segment& segment : chapter.segments){
            if (!ids.insert(segment.id).second || segment.id <= last_id){
                faults.emplace_back(segment.id + ": the segments are not in order");
            }
            last_id = segment.id;
            for (size_t i = 0; i < segment.steps.size(); i++){
                const Step& step = segment.steps[i];
                const std::string where = segment.id + ", step " + std::to_string(i + 1) + ": ";
                if (TYPES.count(step.type) == 0 || ENDS.count(step.end) == 0){
                    faults.emplace_back(where + "no such step: " + step.type + " " + step.end);
                }
                if (step.label.empty()){
                    faults.emplace_back(where + "it has no label");
                }
                if (step.type == "OPTIONS"){
                    continue;
                }
                if (step.type == "THE_END"){
                    if (&chapter != &STORY.back() || &segment != &chapter.segments.back() || i + 1 != segment.steps.size()){
                        faults.emplace_back(where + "the story goes on after its end");
                    }
                    continue;
                }
                if (walks.count(step.walk) == 0){
                    faults.emplace_back(where + "there is no walk " + step.walk);
                    continue;
                }
                used.insert(step.walk);
                static const std::set<std::string> COUNTED = {"CATCH", "TRAIN", "KINDS", "SHOP", "PUSH"};
                if (step.type != "LIFT" && COUNTED.count(step.type) != (step.count > 0 ? 1u : 0u)){
                    faults.emplace_back(where + "only CATCH, TRAIN, KINDS, SHOP and PUSH have a count, and they need one");
                }
                if (step.type == "PUSH" && step.degrees % 90 != 0){
                    faults.emplace_back(where + "a block only goes up, down, left and right");
                }
                if ((step.text == "switch") && step.type != "PUSH"){
                    faults.emplace_back(where + "only a block goes onto a switch");
                }
                if (step.type == "LIFT" && (i == 0 || segment.steps[i - 1].end != "STAND")){
                    faults.emplace_back(where + "no walk ends before the doors of the lift");
                }
                static const std::set<std::string> NO_TOWN = {"", "fighting", "grass", "kinds", "show", "level", "quiz", "end", "a while", "switch"};
                if (step.text == "end" && step.type != "LIFT"){
                    faults.emplace_back(where + "only the list of a lift has an end");
                }
                if ((step.type == "FLY" || step.type == "SHOP") != (step.type != "CATCH" && NO_TOWN.count(step.text) == 0)){
                    faults.emplace_back(where + "only FLY has a town and SHOP something to buy, and they need one");
                }
                if (step.type == "SHOP" && (i == 0 || segment.steps[i - 1].end != "STAND")){
                    faults.emplace_back(where + "no walk ends before the clerk");
                }
                //  A scene leads to the walk after it, and so does a visit to a
                //  Pokemon Center. That begins behind its door, or at the end of
                //  the walk back from a lesson. The block of stone in front of the
                //  player changes the picture: a push has its own place after it.
                if (step.type == "HEAL" && (i == 0 || segment.steps[i - 1].end != "DOOR")
                    && (i < 2 || segment.steps[i - 2].type != "LESSON" || segment.steps[i - 1].end != "STAND")
                ){
                    faults.emplace_back(where + "no door goes into the Pokemon Center");
                }
                if ((step.type == "SCENE" || step.type == "SCENE_CATCH" || step.type == "HEAL" || step.type == "LESSON"
                    || step.type == "LIFT" || step.type == "FLY" || step.type == "SHOP" || step.type == "PUSH"
                    || step.type == "ITEMS")
                    && i + 1 < segment.steps.size() && segment.steps[i + 1].walk != step.walk
                    && segment.steps[i + 1].type != "PUSH"
                ){
                    faults.emplace_back(where + "it ends at " + step.walk + ", and that does not come next");
                }
            }
        }
    }
    for (const MeasuredWalk& walk : list){
        if (used.count(walk.name) == 0){
            faults.emplace_back(walk.name + ": no step uses it");
        }
    }
    return faults;
}


std::string quoted(const std::string& text){
    std::string ret = "\"";
    for (char c : text){
        if (c == '"' || c == '\\'){
            ret += '\\';
        }
        ret += c;
    }
    return ret + "\"";
}

std::string data_header(const std::vector<MeasuredWalk>& list){
    std::ostringstream out;
    out << R"(/*  Pokemon LGPE AutoStory: the story and its walks
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Made by lgpe_storygen (SerialPrograms/Tools/LGPEStoryGen). Do not edit it by
 *  hand: change the story or the walks there, and run it again.
 *
 */

#ifndef PokemonAutomation_PokemonLGPE_AutoStoryData_H
#define PokemonAutomation_PokemonLGPE_AutoStoryData_H

#include "PokemonLGPE_AutoStoryScript.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLGPE{
namespace AutoStoryData{


)";
    for (const MeasuredWalk& walk : list){
        out << "inline constexpr WalkPlaceData " << walk.name << "_PLACES[] = {\n";
        for (const Place& place : walk.places){
            out << "    {" << place.x << ", " << place.y << ", " << quoted(place.view) << (place.slide ? ", true" : "") << "},\n";
        }
        out << "};\ninline constexpr WalkData " << walk.name << "{\n    \"" << walk.name << "\", "
            << walk.name << "_PLACES, " << walk.places.size()
            << (std::find(WALKS_ON_WATER.begin(), WALKS_ON_WATER.end(), walk.name) != WALKS_ON_WATER.end() ? ", true" : "")
            << "\n};\n\n";
    }
    out << "\n";
    for (const Chapter& chapter : STORY){
        for (const Segment& segment : chapter.segments){
            std::string name = "S" + segment.id;
            name[name.find('.')] = '_';
            out << "inline constexpr StepData " << name << "[] = {\n";
            for (const Step& step : segment.steps){
                out << "    {StepType::" << step.type << ", " << quoted(step.label) << ", "
                    << (step.walk.empty() ? std::string("nullptr") : "&" + step.walk) << ", WalkEnd::" << step.end << ", "
                    << step.degrees << ", " << quoted(step.text) << ", " << step.count << "},\n";
            }
            out << "};\n";
        }
    }
    out << "\ninline constexpr SegmentData SEGMENTS[] = {\n";
    for (const Chapter& chapter : STORY){
        for (const Segment& segment : chapter.segments){
            std::string name = "S" + segment.id;
            name[name.find('.')] = '_';
            out << "    {\"" << segment.id << "\", " << quoted(segment.name) << ", " << name << ", "
                << segment.steps.size() << ", " << quoted(segment.badge) << ", " << (segment.training ? "true" : "false") << "},\n";
        }
    }
    out << "};\n\n\n\n}\n}\n}\n}\n#endif\n";
    return out.str();
}

//  The names of the game with their accents, for the guide.
std::string for_people(std::string text){
    for (const auto& [plain, written] : {
        std::pair<std::string, std::string>{"Pokemon", "Pok\xc3\xa9mon"},
        {"Pokedex", "Pok\xc3\xa9" "dex"},
        {"Poke Mart", "Pok\xc3\xa9 Mart"},
        {"Poke Flute", "Pok\xc3\xa9 Flute"},
    }){
        for (size_t at = text.find(plain); at != std::string::npos; at = text.find(plain, at + written.size())){
            text.replace(at, plain.size(), written);
        }
    }
    return text;
}

std::string guide_of(const Walks& walks){
    std::ostringstream out;
    out << "## The checkpoints\n";
    for (const Chapter& chapter : STORY){
        out << "\n### " << for_people(chapter.name) << "\n\n"
            << "| Checkpoint | Starts at | What it does |\n|---|---|---|\n";
        for (const Segment& segment : chapter.segments){
            out << "| `" << segment.id << "` " << for_people(segment.name) << " | " << for_people(segment.start) << " | ";
            bool first = true;
            for (const Step& step : segment.steps){
                out << (first ? "" : "<br>") << for_people(step.label);
                first = false;
                if (step.type == "WALK"){
                    out << " (" << (int)std::lround(length_of(*walks.at(step.walk))) << " tiles)";
                }
            }
            if (!segment.badge.empty()){
                out << "<br>**" << segment.badge << " Badge**";
            }
            if (segment.training){
                out << "<br>It is played again each time that the battle after it is lost";
            }
            out << " |\n";
        }
    }
    return out.str();
}

std::string read_file(const std::string& path){
    std::ifstream file(path, std::ios::binary);
    if (!file){
        throw std::runtime_error("Cannot read " + path);
    }
    std::ostringstream text;
    text << file.rdbuf();
    std::string ret = text.str();
    std::erase(ret, '\r');
    return ret;
}
//  The files of the repository have CRLF.
void write_file(const std::string& path, const std::string& text){
    std::ofstream file(path, std::ios::binary);
    for (char c : text){
        if (c == '\n'){
            file << '\r';
        }
        file << c;
    }
    if (!file.flush()){
        throw std::runtime_error("Cannot write " + path);
    }
    std::printf("wrote %s\n", path.c_str());
}

}   //  namespace


int generate(const std::vector<MeasuredWalk>& list, const std::string& guide, const std::string& out){
    Walks walks;
    for (const MeasuredWalk& walk : list){
        walks[walk.name] = &walk;
    }
    const std::vector<std::string> faults = faults_of(list, walks);
    for (const std::string& fault : faults){
        std::fprintf(stderr, "%s\n", fault.c_str());
    }
    if (!faults.empty()){
        return 1;
    }
    std::filesystem::create_directories(out);
    write_file(out + "/PokemonLGPE_AutoStoryData.h", data_header(list));
    write_file(out + "/LGPE-AUTOSTORY.md", read_file(guide) + "\n" + guide_of(walks));
    return 0;
}


}
}
