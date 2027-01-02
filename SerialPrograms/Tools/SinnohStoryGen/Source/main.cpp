/*  Sinnoh Story Generator
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "BattleData.h"
#include "BattleData_Diamond.h"
#include "Decomp.h"
#include "Decomp_Platinum.h"
#include "DsStoryJson.h"
#include "Guide.h"
#include "Maps.h"
#include "Plans.h"
#include "Script.h"
#include "Story.h"
#include "PlatinumGuide.h"
#include "StoryJson.h"
#include "Tiles.h"
#include "World.h"

#include <algorithm>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace PokemonAutomation::SinnohStoryGen;


void print_map(std::ostream& out, const Decomp& decomp, const MapHeader& map){
    out << map.id << " " << map.name << " section " << map.section << " matrix " << map.matrix << " scripts "
        << map.scripts << " init " << map.init_scripts << " messages " << map.messages << " events " << map.events
        << " wild " << map.encounters << " type " << map.map_type << " bike " << map.bike << " run " << map.run
        << " rope " << map.escape_rope << " fly " << map.fly << "\n";
    const InitScripts& init = decomp.init_scripts(map.init_scripts);
    out << "on transition " << init.on_transition << ", on resume " << init.on_resume << ", on load " << init.on_load << "\n";
    for (const FrameScript& frame : init.on_frame){
        out << "on frame " << decomp.names().var(frame.var) << " == " << frame.value << " -> " << frame.script << "\n";
    }
    const ZoneEvents& events = decomp.events(map.events);
    for (const BgEvent& event : events.signs){
        out << "sign (" << event.x << ", " << event.z << ") kind " << event.kind << " facing " << event.facing
            << " script " << event.script << "\n";
    }
    for (const ObjectEvent& event : events.objects){
        out << "object " << event.id << " (" << event.x << ", " << event.z << ", y " << event.y / 4096 << ") " << decomp.names().gfx_name(event.gfx)
            << " " << decomp.names().movement(event.movement) << " facing " << event.facing << " trainer " << event.trainer_type
            << " flag " << (event.flag == 0 ? std::string("-") : decomp.names().flag(event.flag)) << " script " << event.script << " data "
            << event.data0 << "," << event.data1 << "," << event.data2 << " range " << event.range_x << "," << event.range_z << "\n";
    }
    for (size_t i = 0; i < events.warps.size(); i++){
        const WarpEvent& event = events.warps[i];
        out << "warp " << i << " (" << event.x << ", " << event.z << ") -> "
            << (event.map < static_cast<int>(decomp.maps().size()) ? decomp.map(event.map).name : std::to_string(event.map))
            << " #" << event.warp << "\n";
    }
    for (const CoordEvent& event : events.triggers){
        out << "trigger (" << event.x << ", " << event.z << ") " << event.width << "x" << event.length << " y " << event.y << " "
            << decomp.names().var(event.var) << " == " << event.value << " -> " << event.script << "\n";
    }
}


//  The tiles around the player: # wall, letters and signs for what is special.
void print_tiles(std::ostream& out, const World& world, int around){
    //  And lower case p: where the player can walk to.
    std::set<std::pair<int, int>> reached;
    World::Goal anywhere;
    anywhere.here = [&](const Place& place){
        reached.emplace(place.x, place.z);
        return false;
    };
    static_cast<void>(world.distance(anywhere));
    for (int z = std::max(0, world.z() - around); z <= world.z() + around; z++){
        std::string line;
        for (int x = std::max(0, world.x() - around); x <= world.x() + around; x++){
            const int tile = world.behaviour(x, z);
            char ch = world.blocked_tile(x, z) ? '#' : '.';
            if (tile == Tiles::ROCK_CLIMB_NS || tile == Tiles::ROCK_CLIMB_EW){
                ch = 'R';
            }else if (tile == Tiles::WATERFALL){
                ch = 'V';
            }else if (Tiles::is_surfable(tile)){
                ch = 'w';
            }else if (tile == Tiles::ICE){
                ch = 'i';
            }else if (Tiles::is_grass(tile)){
                ch = '"';
            }else if (tile >= 0x38 && tile <= 0x3B){
                ch = "ewns"[tile - 0x38];
            }else if (Tiles::is_bridge(tile)){
                ch = '=';
            }
            for (const WarpEvent& warp : world.events().warps){
                ch = warp.x == x && warp.z == z ? '>' : ch;
            }
            for (const CoordEvent& event : world.events().triggers){
                bool on = x >= event.x && x < event.x + event.width && z >= event.z && z < event.z + event.length;
                ch = on && world.var(event.var) == event.value ? '!' : ch;
            }
            for (const Object& object : world.objects()){
                if (object.x == x && object.z == z){
                    ch = object.event.gfx == 84 ? 'O' : object.event.gfx == 85 ? 'o' : '@';
                }
            }
            if (ch == '.' && reached.count({x, z}) != 0){
                ch = 'p';
            }
            line += x == world.x() && z == world.z() ? 'P' : ch;
        }
        out << z << " " << line << "\n";
    }
}


//  Steps typed by hand, to find the way for the next chapter.
void explore(Story& story, std::istream& in, std::ostream& out){
    World& world = story.world();
    std::vector<World> before;
    std::string line;
    while (std::getline(in, line)){
        std::istringstream words(line);
        std::string command;
        std::vector<std::string> args;
        std::string word;
        words >> command;
        while (words >> word){
            args.emplace_back(word);
        }
        if (command.empty() || command[0] == '#'){
            continue;
        }
        auto number = [&](size_t index){ return index < args.size() ? std::stoi(args[index]) : 0; };
        out << "> " << line << "\n";
        if (command != "undo" && command != "look" && command != "tiles" && command != "script" && command != "var" && command != "flag" && command.find("mark") != 0){
            before.emplace_back(world);
        }
        try{
            if (command == "go"){
                for (const std::string& map : args){
                    story.go(map);
                }
            }else if (command == "talk"){
                for (size_t i = 1; i < args.size(); i++){
                    world.answer(number(i));
                }
                story.talk(number(0));
            }else if (command == "check"){
                for (size_t i = 2; i < args.size(); i++){
                    world.answer(number(i));
                }
                story.check(number(0), number(1));
            }else if (command == "trigger"){
                story.trigger(number(0));
            }else if (command == "walk"){
                story.walk(number(0), number(1));
            }else if (command == "warp"){
                story.warp(static_cast<size_t>(number(0)));
            }else if (command == "answer"){
                story.answer(number(0));
            }else if (command == "press" || command == "push"){
                Dir dir = args[0] == "n" ? Dir::North : args[0] == "s" ? Dir::South : args[0] == "w" ? Dir::West : Dir::East;
                int times = args.size() > 1 ? number(1) : 1;
                if (command == "press"){
                    story.press(dir, times);
                }else{
                    story.push(dir, times);
                }
            }else if (command == "lift"){
                story.lift(number(0), number(1));
            }else if (command == "water"){
                story.down_the_water();
            }else if (command == "boulder"){
                story.boulder(number(0), number(1), number(2));
            }else if (command == "heal"){
                story.heal();
            }else if (command == "center"){
                story.visit_center(args[0]);
            }else if (command == "item"){
                story.item(number(0));
            }else if (command == "catch"){
                if (world.on_ds()){
                    story.catch_wild(args[0]);
                }else{
                    story.catch_one(args[0]);
                }
            }else if (command == "bicycle"){
                story.bicycle(number(0) != 0);
            }else if (command == "beat"){
                story.beat(number(0));
            }else if (command == "teach"){
                story.teach(args.at(0), args.at(1));
            }else if (command == "shop"){
                Story::Shopping list;
                for (size_t i = 1; i + 1 < args.size(); i += 2){
                    list.emplace_back(args[i], number(i + 1));
                }
                story.shop(number(0), list);
            }else if (command == "doors"){
                //  door:warp, as "0:1 1:2 2:3"
                std::vector<std::pair<int, size_t>> doors;
                for (const std::string& door : args){
                    doors.emplace_back(std::stoi(door), static_cast<size_t>(std::stoi(door.substr(door.find(':') + 1))));
                }
                story.right_door(doors);
            }else if (command == "money"){
                out << world.money() << "\n";
            }else if (command == "fly"){
                story.fly(args[0]);
            }else if (command == "look"){
                world.describe(out, !args.empty());
            }else if (command == "tiles"){
                print_tiles(out, world, args.empty() ? 16 : number(0));
            }else if (command == "undo"){
                //  Back to before the last step (or more of them).
                for (int i = args.empty() ? 1 : number(0); i > 0 && !before.empty(); i--){
                    world = before.back();
                    before.pop_back();
                }
                continue;
            }else if (command == "var"){
                out << world.var(number(0)) << "\n";
            }else if (command == "flag"){
                out << world.flag(number(0)) << "\n";
            }else if (command == "trace"){
                world.set_trace(number(0) == 0 ? nullptr : &out, number(0) > 1);
            }else if (command == "script"){
                print_script(out, world.decomp(), world.map(), number(0));
            }else if (command == "checkpoint"){
                story.checkpoint(args[0], "");
            }else{
                out << "unknown step\n";
            }
        }catch (const std::exception& e){
            out << "ERROR: " << e.what() << "\n";
        }
        out.flush();
    }
}


void write_file(const std::string& path, const std::string& text){
    std::ofstream file(path, std::ios::binary);
    file << text;
    file.close();
    if (!file){
        throw std::runtime_error("cannot write " + path);
    }
}

//  Another hour is also another day and other luck.
World::Clock clock_at(int hour){
    World::Clock ret;
    ret.hour = hour;
    ret.time = hour < 4 ? 4 : hour < 10 ? 0 : hour < 17 ? 1 : hour < 20 ? 2 : 3;
    ret.day = hour % 7;
    ret.chance = hour;
    return ret;
}

void print_totals(std::ostream& out, Story& story){
    int tiles = 0;
    size_t steps = 0;
    for (const Checkpoint& point : story.checkpoints()){
        tiles += point.journal.tiles;
        steps += point.steps.size();
    }
    out << story.checkpoints().size() << " checkpoints, " << steps << " steps, " << tiles << " tiles, "
        << story.world().battles().size() << " battles, " << story.world().badges() << " badges, "
        << (story.world().finished() ? "in the Hall of Fame" : "not at the end") << "\n";
}


int run(const std::vector<std::string>& args){
    std::string diamond, platinum, command;
    std::string game = "diamond";
    std::vector<std::string> rest;
    int starter = 390;
    World::Clock clock;
    for (size_t i = 0; i < args.size(); i++){
        if (args[i] == "--diamond" && i + 1 < args.size()){
            diamond = args[++i];
        }else if (args[i] == "--platinum" && i + 1 < args.size()){
            platinum = args[++i];
        }else if (args[i] == "--game" && i + 1 < args.size()){
            game = args[++i];
        }else if (args[i] == "--starter" && i + 1 < args.size()){
            const std::string name = args[++i];
            starter = name == "turtwig" ? 387 : name == "chimchar" ? 390 : name == "piplup" ? 393 : 0;
        }else if (args[i] == "--hour" && i + 1 < args.size()){
            clock = clock_at(std::stoi(args[++i]));
        }else if (command.empty()){
            command = args[i];
        }else{
            rest.emplace_back(args[i]);
        }
    }
    const bool plays_platinum = game == "platinum";
    const bool on_ds = plays_platinum || game == "diamond-ds" || game == "pearl-ds";
    if (!on_ds && game != "diamond"){
        std::cerr << "--game diamond, diamond-ds, pearl-ds or platinum\n";
        return 2;
    }
    if ((diamond.empty() && !plays_platinum) || platinum.empty() || command.empty() || starter == 0){
        std::cerr << "sinnoh_storygen --diamond <pret/pokediamond> --platinum <pret/pokeplatinum>"
            << " [--starter turtwig|chimchar|piplup] <command>\n"
            << "    play [until]                 plays the story; exit code 1 when something stops it\n"
            << "    story-json <file> [until]    writes the story for the program\n"
            << "    gen-maps <folder> [map...]   writes the maps for the program (default: all of the story)\n"
            << "    gen-plans <AutoStory> [from] writes the checkpoints for the program, their maps and grounds (default: from 02.01)\n"
            << "    chapter-guide <page> <plans> writes docs/BDSP-AUTOSTORY.md and its plans (docs/images/bdsp-autostory)\n"
            << "    check-maps <folder>          compares with the first 22 maps of the program\n"
            << "    explore [until | -]          steps from the keyboard after that checkpoint\n"
            << "    maps, map <map>, script <map> <number>, check-scripts\n"
            << "sinnoh_storygen --game platinum --platinum <pret/pokeplatinum> [--starter ...] [--hour 0..23] <command>\n"
            << "sinnoh_storygen --game diamond-ds|pearl-ds --diamond <pret/pokediamond> --platinum <pret/pokeplatinum> [...] <command>\n"
            << "    play [until], explore [until | -], maps, map, script, check-scripts: as above\n"
            << "    ds-story <file> [like <file>]  writes the story file for the DS; like: only what is not as in that one\n"
            << "    replay <file>                plays that file again in the model; exit code 1 when it does not hold\n"
            << "    chapter-guide <page>         writes docs/PLATINUM-AUTOSTORY.md or docs/DIAMOND-PEARL-AUTOSTORY.md\n"
            << "    battle-data <file>           writes the tables for the program's battles; of Diamond what is not as in Platinum\n";
        return 2;
    }
    const Decomp::Edition edition =
        game == "diamond-ds" ? Decomp::Edition::Diamond : game == "pearl-ds" ? Decomp::Edition::Pearl : Decomp::Edition::Remakes;
    const Decomp decomp = plays_platinum ? Decomp(platinum) : Decomp(diamond, platinum, edition);
    if (plays_platinum && command == "check-scripts"){
        check_platinum_scripts(std::cout, decomp);
        return 0;
    }
    if (command == "check-scripts"){
        check_scripts(std::cout, decomp);
        return 0;
    }
    if (command == "maps"){
        for (const MapHeader& map : decomp.maps()){
            std::cout << map.id << " " << map.name << " matrix " << map.matrix << "\n";
        }
        return 0;
    }
    if (command == "map" && !rest.empty()){
        const MapHeader& map = decomp.map(rest[0]);
        print_map(std::cout, decomp, map);
        print_scripts(std::cout, decomp, map);
        return 0;
    }
    if (command == "script" && rest.size() >= 2){
        print_script(std::cout, decomp, decomp.map(rest[0]), std::stoi(rest[1]));
        return 0;
    }
    if (command == "play"){
        World world(decomp);
        world.set_starter(starter);
        world.set_clock(clock);
        Story story(world, std::cout);
        const bool ok = play_story(story, rest.empty() ? "" : rest[0], std::cout);
        print_totals(std::cout, story);
        return ok ? 0 : 1;
    }
    if (command == "explore"){
        //  "explore -" from the new game, "explore 04.02" from there.
        World world(decomp);
        world.set_starter(starter);
        world.set_clock(clock);
        Story story(world, std::cout);
        const std::string from = rest.empty() ? "" : rest[0];
        if (from == "-"){
            world.new_game();
            story.checkpoint("new", "");
        }else{
            play_story(story, from, std::cout);
            story.stop_after("");
            story.checkpoint("explore", "");
        }
        explore(story, std::cin, std::cout);
        story.finish();
        return 0;
    }
    if (command == "story-json" && !rest.empty()){
        World world(decomp);
        world.set_starter(starter);
        std::ostringstream report;
        Story story(world, report);
        if (!play_story(story, rest.size() > 1 ? rest[1] : "", report)){
            std::cerr << report.str();
            return 1;
        }
        write_file(rest[0], story_json_text(story_json(story)));
        std::cout << rest[0] << ": " << story.checkpoints().size() << " checkpoints\n";
        return 0;
    }
    if (on_ds && command == "ds-story" && !rest.empty()){
        using PokemonAutomation::FRLGStoryGen::Json;
        std::vector<std::pair<int, Json>> stories;
        for (int species : {390, 387, 393}){
            World world(decomp);
            world.set_starter(species);
            std::ostringstream report;
            Story story(world, report);
            if (!play_story(story, rest.size() == 2 ? rest[1] : "", report)){
                std::cerr << report.str();
                return 1;
            }
            stories.emplace_back(species, ds_story_json(story));
        }
        std::ostringstream hours;
        const Json all = ds_story_any_hour(hours, decomp, ds_story_for_all(stories));
        check_ds_story(std::cout, decomp, Json::parse(ds_story_text(all)));
        write_file(rest[0], ds_story_text(rest.size() == 3 && rest[1] == "like" ? ds_story_like(read_ds_story(rest[2]), all) : all));
        return 0;
    }
    if (on_ds && command == "battle-data" && !rest.empty()){
        const std::string text = plays_platinum ? battle_data_tables(platinum) : diamond_battle_data_tables(decomp, platinum);
        std::cout << rest[0] << (write_battle_data(text, rest[0]) ? ": written\n" : ": the same\n");
        return 0;
    }
    if (on_ds && command == "replay" && !rest.empty()){
        return check_ds_story(std::cout, decomp, read_ds_story(rest[0])) ? 0 : 1;
    }
    if (command == "gen-maps" && !rest.empty()){
        std::set<int> maps;
        for (size_t i = 1; i < rest.size(); i++){
            maps.insert(decomp.map(rest[i]).id);
        }
        if (maps.empty()){
            //  Every map of the story.
            World world(decomp);
            world.set_starter(starter);
            std::ostringstream report;
            Story story(world, report);
            if (!play_story(story, "", report)){
                std::cerr << report.str();
                return 1;
            }
            maps = maps_entered(story);
        }
        std::filesystem::create_directories(rest[0]);
        for (int map : maps){
            write_file(rest[0] + "/" + map_box(decomp, map).name + ".json", runtime_map_text(runtime_map(decomp, map)));
        }
        std::cout << rest[0] << ": " << maps.size() << " maps\n";
        return 0;
    }
    if (on_ds && command == "chapter-guide" && !rest.empty()){
        World world(decomp);
        world.set_starter(starter);
        std::ostringstream report;
        Story story(world, report);
        if (!play_story(story, "", report)){
            std::cerr << report.str();
            return 1;
        }
        std::string text = ds_guide(story);
        for (size_t at = 0; (at = text.find('\n', at)) != std::string::npos; at += 2){
            text.insert(at, 1, '\r');
        }
        write_file(rest[0], text);
        std::cout << rest[0] << ": " << story.checkpoints().size() << " checkpoints\n";
        return 0;
    }
    if (command == "chapter-guide" && rest.size() >= 2){
        World world(decomp);
        world.set_starter(starter);
        std::ostringstream report;
        Story story(world, report);
        if (!play_story(story, "", report)){
            std::cerr << report.str();
            return 1;
        }
        const std::filesystem::path folder(rest[1]);
        const Guide guide = chapter_guide(story, "images/" + folder.filename().string());
        write_file(rest[0], guide.text);
        std::filesystem::create_directories(folder);
        for (const auto& plan : guide.plans){
            write_file((folder / plan.first).string(), plan.second);
        }
        std::cout << rest[0] << ": " << story.checkpoints().size() << " checkpoints, " << guide.plans.size() << " plans\n";
        return 0;
    }
    if (command == "gen-plans" && !rest.empty()){
        return write_plans(decomp, starter, rest[0], rest.size() > 1 ? rest[1] : "02.01", std::cout) ? 0 : 1;
    }
    if (command == "check-maps" && !rest.empty()){
        return check_maps(std::cout, decomp, rest[0]) == 0 ? 0 : 1;
    }
    std::cerr << "unknown command " << command << "\n";
    return 2;
}

int main(int argc, char* argv[]){
    try{
        return run(std::vector<std::string>(argv + 1, argv + argc));
    }catch (const std::exception& e){
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
}
