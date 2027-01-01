/*  BDSP AutoStory Maps Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The built-in story maps (Data/PokemonBDSP_AutoStoryMaps.h): every map
 *  loads, its points and objects stand where they can, and the lookups
 *  find what the story code asks for.
 *
 */

#include <algorithm>
#include <format>
#include <functional>
#include <map>
#include <optional>
#include <ranges>
#include <string>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Data/PokemonBDSP_AutoStoryMaps.h"
#include "PokemonBDSP_AutoStoryMaps_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


namespace{

using Pokemon::MapData;
using Pokemon::MapObject;
using Pokemon::TileKind;
using Pokemon::TilePos;

bool is_ground(TileKind tile){
    return tile == TileKind::OPEN || tile == TileKind::TALL_GRASS;
}

//  The person or item that stands still on `pos`, if any.
const MapObject* standing_object(const MapData& map, const TilePos& pos){
    for (const MapObject& object : map.objects){
        if (!object.wander && object.x == pos.x && object.y == pos.y){
            return &object;
        }
    }
    return nullptr;
}

//  "rocks" for "rocks.3", the point's own name otherwise.
std::string region_of(const std::string& point){
    const size_t dot = point.rfind('.');
    if (dot == std::string::npos || dot + 1 == point.size()){
        return point;
    }
    const bool numbered = std::all_of(point.begin() + dot + 1, point.end(), [](char c){ return '0' <= c && c <= '9'; });
    return numbered ? point.substr(0, dot) : point;
}


//  Every built-in map parses through the shared loader, named as its file.
UnitTestResult test_story_maps_load(Logger& logger){
    if (bdsp_map_json().empty()){
        return std::string("No built-in maps.");
    }
    for (const auto& [name, json] : bdsp_map_json()){
        try{
            const MapData& map = story_map(name);
            if (map.name != name){
                return std::format("{}.json: story_map() returned \"{}\".", name, map.name);
            }
            logger.log(std::format(
                "{}: {} x {}, {} points, {} objects, {} patches",
                name, map.tiles.width, map.tiles.height, map.points.size(), map.objects.size(), map.patches.size()
            ));
        }catch (Exception& e){
            return std::format("{}: {}: {}", name, e.name(), e.message());
        }
    }
    return true;
}


//  What a named point must be on. Points not listed are ground the player
//  stands on, with nobody standing there.
enum class PointOn{
    DOOR,
    SIGN,
    PERSON,     //  someone stands still there
    WALL,       //  a rock until smashed
};
struct PointCase{
    std::string map;
    std::string point;      //  a point, or a region for all its tiles
    PointOn on;
};

const std::vector<PointCase>& point_cases(){
    static const std::vector<PointCase> cases{
        {.map = "Route201", .point = "border_sign", .on = PointOn::SIGN},
        {.map = "Route202", .point = "trainer_tristan", .on = PointOn::PERSON},
        {.map = "Route202", .point = "trainer_natalie", .on = PointOn::PERSON},
        {.map = "Route202", .point = "trainer_logan", .on = PointOn::PERSON},
        {.map = "Route204North", .point = "trainer_twin_left", .on = PointOn::PERSON},
        {.map = "Route204North", .point = "trainer_twin_right", .on = PointOn::PERSON},
        {.map = "Route204North", .point = "trainer_taylor", .on = PointOn::PERSON},
        {.map = "Route204North", .point = "trainer_brandon", .on = PointOn::PERSON},
        {.map = "Route204South", .point = "trainer_samantha", .on = PointOn::PERSON},
        {.map = "Route204South", .point = "trainer_sarah", .on = PointOn::PERSON},
        {.map = "Route204South", .point = "trainer_tyler", .on = PointOn::PERSON},
        {.map = "SandgemTown", .point = "lab_door", .on = PointOn::DOOR},
        {.map = "SandgemTown", .point = "pokemon_center_door", .on = PointOn::DOOR},
        {.map = "SandgemTown", .point = "pokemon_center_sign", .on = PointOn::SIGN},
        {.map = "SandgemTown", .point = "poke_mart_door", .on = PointOn::DOOR},
        {.map = "JubilifeCity", .point = "trainers_school_door", .on = PointOn::DOOR},
        {.map = "JubilifeCity", .point = "pokemon_center_door", .on = PointOn::DOOR},
        {.map = "JubilifeCity", .point = "tv_station_door", .on = PointOn::DOOR},
        {.map = "JubilifeCity", .point = "poketch_president", .on = PointOn::PERSON},
        {.map = "JubilifeCity", .point = "clown_mart", .on = PointOn::PERSON},
        {.map = "JubilifeCity", .point = "clown_tv_station", .on = PointOn::PERSON},
        {.map = "JubilifeCity", .point = "clown_poketch_company", .on = PointOn::PERSON},
        {.map = "OreburghCity", .point = "pokemon_center_door", .on = PointOn::DOOR},
        {.map = "OreburghCity", .point = "gym_door", .on = PointOn::DOOR},
        {.map = "OreburghCity", .point = "gate_mouth", .on = PointOn::DOOR},
        {.map = "OreburghGym", .point = "roark", .on = PointOn::PERSON},
        {.map = "OreburghGym", .point = "trainer_first_tier", .on = PointOn::PERSON},
        {.map = "OreburghGym", .point = "trainer_second_tier", .on = PointOn::PERSON},
        {.map = "OreburghMine", .point = "roark", .on = PointOn::PERSON},
        {.map = "RavagedPath", .point = "rocks", .on = PointOn::WALL},
        {.map = "FloaromaTown", .point = "old_woman", .on = PointOn::PERSON},
        {.map = "FloaromaTown", .point = "old_man", .on = PointOn::PERSON},
        {.map = "FloaromaTown", .point = "pokemon_center_door", .on = PointOn::DOOR},
        {.map = "TwinleafTown", .point = "player_house_door", .on = PointOn::DOOR},
        {.map = "TwinleafTown", .point = "rival_house_door", .on = PointOn::DOOR},
        {.map = "PlayerHouse1F", .point = "mom", .on = PointOn::PERSON},
        {.map = "PlayerHouse1F", .point = "door", .on = PointOn::DOOR},
        {.map = "RivalHouse1F", .point = "door", .on = PointOn::DOOR},
        {.map = "RowansLab", .point = "door", .on = PointOn::DOOR},
    };
    return cases;
}

//  An error naming what `pos` should be, or empty when it is.
std::string check_point_on(const MapData& map, const TilePos& pos, PointOn on){
    const TileKind tile = map.tiles.at(pos);
    const MapObject* object = standing_object(map, pos);
    switch (on){
    case PointOn::DOOR:
        return tile == TileKind::DOOR ? "" : "not a door";
    case PointOn::SIGN:
        return tile == TileKind::SIGN ? "" : "not a sign";
    case PointOn::PERSON:
        return is_ground(tile) && object != nullptr && object->kind == Pokemon::ObjectKind::NPC ? "" : "nobody stands still there";
    case PointOn::WALL:
        return tile == TileKind::WALL ? "" : "not a wall";
    }
    throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "Unknown PointOn.");
}

std::string check_ground(const MapData& map, const TilePos& pos){
    if (!is_ground(map.tiles.at(pos))){
        return std::format("'{}', not ground", Pokemon::glyph_of(map.tiles.at(pos)));
    }
    return standing_object(map, pos) == nullptr ? "" : "someone stands there";
}


//  What the generator of the maps after Floaroma names is not where the player
//  stands, but what the map has there: a door (or the ground it opens in), a
//  tree to cut, a waterfall.
std::optional<std::vector<TileKind>> generated_point_on(const std::string& region){
    static const std::map<std::string, std::vector<TileKind>> THINGS{
        {"berry_soils", {TileKind::WALL}},
        {"cut_trees", {TileKind::WALL}},
        {"rock_climb", {TileKind::WALL}},
        {"rock_smashs", {TileKind::WALL}},
        {"strength_boulders", {TileKind::WALL}},
        {"vents", {TileKind::WALL}},
        {"waterfall", {TileKind::WATER}},
    };
    const auto found = THINGS.find(region);
    if (found != THINGS.end()){
        return found->second;
    }
    if (region.starts_with("warp_")){
        return std::vector<TileKind>{TileKind::DOOR, TileKind::OPEN, TileKind::WALL};
    }
    return std::nullopt;
}

//  Every point is ground with nobody on it, unless point_cases() says
//  otherwise; every numbered region runs from 1 with no gap; every case
//  names a point the map has; every warp leads to a point that exists.
UnitTestResult test_story_map_points(Logger& logger){
        for (const PointCase& item : point_cases()){
            const MapData& map = story_map(item.map);
            if (!map.points.contains(item.point) && !map.points.contains(item.point + ".1")){
                return std::format("{}: no point or region \"{}\".", item.map, item.point);
            }
        }
        size_t checked = 0;
        for (const auto& [name, json] : bdsp_map_json()){
            const MapData& map = story_map(name);
            for (const auto& [point, pos] : map.points){
                const std::string region = region_of(point);
                //  map_region() counts from 1 and stops at a gap.
                if (region != point && std::stoul(point.substr(region.size() + 1)) > map_region(name, region).size()){
                    return std::format("{}: {} is not reached counting {}.1, {}.2, ...", name, point, region, region);
                }
                if (const auto kinds = generated_point_on(region)){
                    if (std::find(kinds->begin(), kinds->end(), map.tiles.at(pos)) == kinds->end()){
                        return std::format("{}: {} {} is on '{}'.", name, point, Pokemon::to_string(pos), Pokemon::glyph_of(map.tiles.at(pos)));
                    }
                    checked++;
                    continue;
                }
                const auto it = std::ranges::find_if(point_cases(), [&](const PointCase& item){
                    return item.map == name && item.point == region;
                });
                const std::string error = it == point_cases().end() ? check_ground(map, pos) : check_point_on(map, pos, it->on);
                if (!error.empty()){
                    return std::format("{}: {} {}: {}.", name, point, Pokemon::to_string(pos), error);
                }
                checked++;
            }
            for (const Pokemon::MapWarp& warp : map.warps){
                if (!warp.to){
                    return std::format("{}: the warp at {} leads nowhere.", name, Pokemon::to_string(TilePos{warp.x, warp.y}));
                }
                try{
                    map_point(warp.to->map, warp.to->point);
                }catch (InternalProgramError& e){
                    return std::format("{}: the warp at {}: {}", name, Pokemon::to_string(TilePos{warp.x, warp.y}), e.message());
                }
            }
        }
        logger.log(std::format("{} points checked.", checked));
        return true;
}


//  Everyone stands on ground, and a wanderer's box holds their tile. Swimmers
//  are in the water, and a cyclist of Route 206 rides over the way out of the
//  cave below.
bool stands_well(const std::string& object, TileKind tile){
    return is_ground(tile) || (tile == TileKind::WATER && object.starts_with("swimmer_")) ||
        (tile == TileKind::DOOR && object.starts_with("cyclist_"));
}
UnitTestResult test_story_map_objects(Logger& logger){
        size_t checked = 0;
        for (const auto& [name, json] : bdsp_map_json()){
            const MapData& map = story_map(name);
            for (const MapObject& object : map.objects){
                const TilePos pos{object.x, object.y};
                if (!stands_well(object.name, map.tiles.at(pos))){
                    return std::format("{}: {} stands on '{}' at {}.", name, object.name, Pokemon::glyph_of(map.tiles.at(pos)), Pokemon::to_string(pos));
                }
                const auto& box = object.wander;
                if (box && (pos.x < box->x0 || pos.x > box->x1 || pos.y < box->y0 || pos.y > box->y1)){
                    return std::format("{}: {} at {} is outside their wander box.", name, object.name, Pokemon::to_string(pos));
                }
                checked++;
            }
        }
        logger.log(std::format("{} objects checked.", checked));
        return true;
}


//  Route 202's regions are the tiles the story code computed before they
//  were data: each case is the old helper's loop, over the map's tiles.
struct RegionCase{
    std::string region;
    std::function<std::vector<TilePos>(const MapData& map)> old_helper;
};

//  The tiles of a box, both corners inclusive, row by row, that someone
//  can stand on: ground with nobody standing still there.
std::vector<TilePos> standable_in_box(const MapData& map, const TilePos& low, const TilePos& high){
    std::vector<TilePos> tiles;
    for (int y = low.y; y <= high.y; y++){
        for (int x = low.x; x <= high.x; x++){
            if (map.tiles.contains({x, y}) && is_ground(map.tiles.at({x, y})) && standing_object(map, {x, y}) == nullptr){
                tiles.push_back({x, y});
            }
        }
    }
    return tiles;
}

std::vector<TilePos> after_training_area(const MapData& map){
    const TilePos catch_spot = map_point(map.name, "catch_spot");
    return standable_in_box(map, {catch_spot.x - 1, catch_spot.y - 2}, {catch_spot.x + 1, catch_spot.y + 2});
}

UnitTestResult test_route202_regions(Logger& logger){
        const std::vector<RegionCase> cases{
            {
                .region = "catch_save_area",    //  story_catch_save_area()
                .old_helper = [](const MapData& map){ return standable_in_box(map, {15, 25}, {21, 29}); },
            },
            {
                .region = "after_training_area",    //  story_after_training_area()
                .old_helper = after_training_area,
            },
            {
                .region = "catch_grass",    //  the story table's catch_grass()
                .old_helper = [](const MapData& map){
                    std::vector<TilePos> grass = after_training_area(map);
                    std::erase_if(grass, [&](const TilePos& pos){ return map.tiles.at(pos) != TileKind::TALL_GRASS; });
                    return grass;
                },
            },
            {
                .region = "jubilife_exit",  //  the story table's jubilife_exit()
                .old_helper = [](const MapData& map){ return standable_in_box(map, {0, 0}, {map.tiles.width - 1, 3}); },
            },
        };
        const MapData& map = story_map("Route202");
        for (const RegionCase& item : cases){
            const std::vector<TilePos> region = map_region("Route202", item.region);
            const std::vector<TilePos> expected = item.old_helper(map);
            if (region != expected){
                return std::format("Route202 {}: {} tiles, the old helper computes {}.", item.region, region.size(), expected.size());
            }
            logger.log(std::format("Route202 {}: {} tiles.", item.region, region.size()));
        }
        return true;
}


//  map_point() and map_region() find what the story asks for, regions in
//  order, and throw for what a map does not have.
struct LookupCase{
    std::string name;
    std::function<std::vector<TilePos>()> lookup;
    //  The tiles, or empty when the lookup must throw InternalProgramError.
    std::vector<TilePos> expected;
};

UnitTestResult test_story_map_lookups(Logger&){
        const std::vector<LookupCase> cases{
            {
                .name = "a point",
                .lookup = []{ return std::vector<TilePos>{map_point("SandgemTown", "pokemon_center_door")}; },
                .expected = {{17, 10}},
            },
            {
                .name = "a region, in order",
                .lookup = []{ return map_region("Route204North", "floaroma_waypoints"); },
                .expected = {{20, 27}, {11, 27}, {11, 22}, {19, 22}, {19, 12}, {11, 12}, {11, 5}},
            },
            {
                .name = "an unknown map",
                .lookup = []{ return std::vector<TilePos>{map_point("Route299", "door")}; },
                .expected = {},
            },
            {
                .name = "an unknown point",
                .lookup = []{ return std::vector<TilePos>{map_point("SandgemTown", "gym_door")}; },
                .expected = {},
            },
            {
                .name = "a point is not a region",
                .lookup = []{ return map_region("SandgemTown", "lab_door"); },
                .expected = {},
            },
        };
        for (const LookupCase& item : cases){
            std::vector<TilePos> tiles;
            try{
                tiles = item.lookup();
            }catch (InternalProgramError&){
                if (item.expected.empty()){
                    continue;
                }
                return item.name + ": threw InternalProgramError.";
            }
            if (tiles != item.expected){
                std::string read;
                for (const TilePos& pos : tiles){
                    read += " " + Pokemon::to_string(pos);
                }
                return std::format("{}: read{}, expected {} tiles{}.", item.name, read, item.expected.size(),
                    item.expected.empty() ? " (an InternalProgramError)" : "");
            }
        }
        return true;
}


struct StoryMapsCase{
    struct Input{
        std::function<UnitTestResult(Logger&)> body;
    };
    struct Expectation{
    };
    std::string name;
    Input input;
    Expectation expectation;
};

class Test_StoryMaps : public UnitTest{
public:
    explicit Test_StoryMaps(StoryMapsCase test_case)
        : UnitTest("PokemonBDSP::AutoStory - Maps: " + test_case.name)
        , m_case(std::move(test_case))
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        try{
            return m_case.input.body(logger);
        }catch (Exception& e){
            return std::string(e.name()) + ": " + e.message();
        }
    }

private:
    StoryMapsCase m_case;
};

} // namespace


const StoryMapsCase STORY_MAPS_CASES[] = {
    {.name = "the built-in JSON maps load", .input = {test_story_maps_load}, .expectation = {}},
    {.name = "points stand where they can", .input = {test_story_map_points}, .expectation = {}},
    {.name = "objects stand on open ground", .input = {test_story_map_objects}, .expectation = {}},
    {.name = "map_point() and map_region()", .input = {test_story_map_lookups}, .expectation = {}},
    {.name = "Route 202's regions are what the story computed", .input = {test_route202_regions}, .expectation = {}},
};

void add_tests_AutoStory_Maps(UnitTestDatabase& database){
    for (const auto& item : STORY_MAPS_CASES){
        database.add<Test_StoryMaps>(item);
    }
}



} // namespace PokemonBDSP
} // namespace NintendoSwitch
} // namespace PokemonAutomation
