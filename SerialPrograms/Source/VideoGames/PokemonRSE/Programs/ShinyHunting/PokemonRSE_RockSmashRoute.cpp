/*  Pokemon RSE Rock Smash Route
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <map>
#include <set>
#include <string>
#include <utility>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "PokemonRSE_HuntRouteCheck.h"
#include "PokemonRSE_RockSmashRoute.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

using PokemonFRLG::LegEnd;
using PokemonFRLG::MapPreview;
using PokemonFRLG::RunKind;
using PokemonFRLG::StoryLeg;
using PokemonFRLG::StoryRun;
using PokemonFRLG::StoryScript;


namespace{


constexpr const char* MAP_NAMES[] = {
    "Route 114",
    "Meteor Falls 1F 1R",
    "Granite Cave B2F",
    "Granite Cave B1F",
};
constexpr uint16_t ROUTE_114 = 0;
constexpr uint16_t METEOR_FALLS = 1;
constexpr uint16_t CAVE_B2F = 2;
constexpr uint16_t CAVE_B1F = 3;

constexpr RunKind CAVE = RunKind::CHECKED;

constexpr StoryRun RUNS[] = {
    //  Route 114.
    {DPAD_RIGHT, 2, RunKind::WALK},     //  0
    {DPAD_LEFT, 2, RunKind::WALK},      //  1
    {DPAD_UP, 1, RunKind::WALK},
    //  Granite Cave B2F.
    {DPAD_DOWN, 1, CAVE},               //  3
    {DPAD_LEFT, 22, CAVE},
    {DPAD_UP, 1, CAVE},
    {DPAD_DOWN, 1, CAVE},               //  6
    {DPAD_LEFT, 1, CAVE},
    {DPAD_DOWN, 1, CAVE},               //  8
    {DPAD_LEFT, 2, CAVE},
    {DPAD_UP, 1, CAVE},
    {DPAD_DOWN, 2, CAVE},               //  11
    {DPAD_LEFT, 1, CAVE},
    {DPAD_RIGHT, 1, CAVE},              //  13
    {DPAD_DOWN, 5, CAVE},
    {DPAD_RIGHT, 2, CAVE},              //  15
    {DPAD_LEFT, 2, CAVE},               //  16
    {DPAD_UP, 6, CAVE},
    {DPAD_RIGHT, 17, CAVE},
    {DPAD_UP, 1, CAVE},
    {DPAD_RIGHT, 8, CAVE},
    {DPAD_UP, 1, CAVE},
    //  Granite Cave B1F.
    {DPAD_UP, 1, CAVE},                 //  22
    {DPAD_DOWN, 1, CAVE},
};

constexpr MapPreview NO_PICTURE = MapPreview::NONE;

constexpr StoryLeg LEGS[] = {
    //  Out of Meteor Falls, to the rock at (11, 64).
    {"RockRoute114", 0, 1, DPAD_DOWN, DPAD_NONE, DPAD_RIGHT, LegEnd::INTERACT, false, false, NO_PICTURE, true, ROUTE_114, 8, 64},
    {"RockToMeteorFalls", 1, 2, DPAD_RIGHT, DPAD_NONE, DPAD_NONE, LegEnd::WARP_STEP, false, false, NO_PICTURE, true, ROUTE_114, 10, 64},
    {"RockOutOfMeteorFalls", 3, 0, DPAD_UP, DPAD_DOWN, DPAD_NONE, LegEnd::WARP_PUSH, false, false, NO_PICTURE, false, METEOR_FALLS, 27, 18},
    //  From the ladder at (29, 13), to the rocks at (7, 12), (5, 14), (3, 14),
    //  (2, 16), (3, 21), (4, 22) and (6, 22).
    {"RockGranite1", 3, 3, DPAD_NONE, DPAD_NONE, DPAD_UP, LegEnd::INTERACT, true, true, NO_PICTURE, false, CAVE_B2F, 29, 13},
    {"RockGranite2", 6, 2, DPAD_NONE, DPAD_NONE, DPAD_LEFT, LegEnd::INTERACT, true, true, NO_PICTURE, false, CAVE_B2F, 7, 13},
    {"RockGranite3", 8, 3, DPAD_NONE, DPAD_NONE, DPAD_LEFT, LegEnd::INTERACT, true, true, NO_PICTURE, false, CAVE_B2F, 6, 14},
    {"RockGranite4", 11, 2, DPAD_NONE, DPAD_NONE, DPAD_LEFT, LegEnd::INTERACT, true, true, NO_PICTURE, false, CAVE_B2F, 4, 14},
    {"RockGranite5", 13, 2, DPAD_NONE, DPAD_NONE, DPAD_LEFT, LegEnd::INTERACT, true, true, NO_PICTURE, false, CAVE_B2F, 3, 16},
    {"RockGranite6", 15, 0, DPAD_NONE, DPAD_NONE, DPAD_DOWN, LegEnd::INTERACT, true, true, NO_PICTURE, false, CAVE_B2F, 4, 21},
    {"RockGranite7", 15, 1, DPAD_NONE, DPAD_NONE, DPAD_DOWN, LegEnd::INTERACT, true, true, NO_PICTURE, false, CAVE_B2F, 4, 21},
    //  Back to the ladder, up, and down again.
    {"RockGraniteLadder", 16, 6, DPAD_NONE, DPAD_NONE, DPAD_NONE, LegEnd::WARP_STEP, true, true, NO_PICTURE, false, CAVE_B2F, 6, 21},
    {"RockGraniteB1F", 22, 2, DPAD_NONE, DPAD_NONE, DPAD_NONE, LegEnd::WARP_STEP, true, true, NO_PICTURE, false, CAVE_B1F, 29, 13},
};


}   //  namespace



const StoryScript& rock_smash_script(){
    static const StoryScript script{
        RUNS, std::size(RUNS),
        LEGS, std::size(LEGS),
        nullptr, 0,
        nullptr, 0,
        nullptr, 0,
        MAP_NAMES, std::size(MAP_NAMES),
    };
    return script;
}

const std::vector<RockSmashWalk>& rock_smash_round(RockSmashPlace place){
    static const std::vector<RockSmashWalk> ROUTE{
        {0, true}, {1, false}, {2, false},
    };
    static const std::vector<RockSmashWalk> GRANITE{
        {3, true}, {4, true}, {5, true}, {6, true}, {7, true}, {8, true}, {9, true},
        {10, false}, {11, false},
    };
    return place == RockSmashPlace::ROUTE_114 ? ROUTE : GRANITE;
}



//  ---------------------------------------------------------------- the tests

namespace{


//  The ground of the two places. 'R': a rock.
const std::map<std::string, RouteGround>& grounds(){
    static const std::map<std::string, RouteGround> ret{
        {"Route 114", {4, 62, {
            "###########",
            "####W##.###",
            "####...R#..",
            "###....##..",
        }}},
        {"Meteor Falls 1F 1R", {26, 18, {
            "?W?",
        }}},
        {"Granite Cave B2F", {0, 11, {
            "##########..#..#..##..##########",
            "#######R....#.....#...........##",
            "######......###.###..........W##",
            "###R.R........................##",
            "###...................##########",
            "##R.........###########......###",
            "##.....######................###",
            "##.....#.....................###",
            "####.###...........######....###",
            "###.......##.......######....###",
            "###R.......#...###########..W###",
            "####R.R........###########...###",
        }}},
        {"Granite Cave B1F", {27, 11, {
            "#?###",
            "...##",
            "..W##",
            "...##",
        }}},
    };
    return ret;
}

//  Walks the legs over that ground: no step into a wall or a rock, each rock
//  of the place once, and the round ends where it starts.
class Test_RockSmashRoute : public UnitTest{
public:
    Test_RockSmashRoute()
        : UnitTest("PokemonRSE::rock_smash_round() - the walks fit the ground")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (RockSmashPlace place : {RockSmashPlace::ROUTE_114, RockSmashPlace::GRANITE_CAVE}){
            const std::string error = check(place);
            if (!error.empty()){
                return (place == RockSmashPlace::ROUTE_114 ? "Route 114: " : "Granite Cave: ") + error;
            }
        }
        return true;
    }

private:
    //  Where the warps lead: to the first tile that the player stands on there.
    static bool through(RouteTile& tile){
        static const std::vector<std::pair<RouteTile, RouteTile>> WARPS{
            {{"Route 114", 8, 63}, {"Meteor Falls 1F 1R", 27, 18}},
            {{"Meteor Falls 1F 1R", 27, 18}, {"Route 114", 8, 64}},
            {{"Granite Cave B2F", 29, 13}, {"Granite Cave B1F", 29, 13}},
            {{"Granite Cave B1F", 29, 13}, {"Granite Cave B2F", 29, 13}},
        };
        for (const auto& warp : WARPS){
            if (warp.first == tile){
                tile = warp.second;
                return true;
            }
        }
        return false;
    }

    static std::string check(RockSmashPlace place){
        const StoryScript& script = rock_smash_script();
        const std::vector<RockSmashWalk>& round = rock_smash_round(place);
        const RouteTile first = route_leg_start(script, script.leg(round.front().leg));
        RouteTile at = first;
        std::set<std::pair<int, int>> smashed;
        for (const RockSmashWalk& walk : round){
            if (walk.leg < 0 || (size_t)walk.leg >= script.leg_count){
                return "a leg that is not there";
            }
            const StoryLeg& leg = script.leg(walk.leg);
            const std::string name = leg.name;
            const RouteGround& ground = grounds().at(at.map);
            const std::string error = walk_route_leg(script, leg, ground, at);
            if (!error.empty()){
                return error;
            }
            if (walk.rock != (leg.end == LegEnd::INTERACT)){
                return name + ": the end does not fit";
            }
            if (walk.rock){
                const int x = at.x + route_dx(leg.face);
                const int y = at.y + route_dy(leg.face);
                if (ground.at(x, y) != 'R'){
                    return name + ": no rock in front of " + at.text();
                }
                if (!smashed.emplace(x, y).second){
                    return name + ": the same rock again";
                }
            }else if (!through(at)){
                return name + ": no warp on " + at.text();
            }
        }
        if (!(at == first)){
            return "the round ends on " + at.text() + " instead of " + first.text();
        }
        size_t rocks = 0;
        for (const std::string& row : grounds().at(first.map).rows){
            for (char c : row){
                rocks += c == 'R' ? 1 : 0;
            }
        }
        if (smashed.size() != rocks){
            return std::to_string(smashed.size()) + " of " + std::to_string(rocks) + " rocks";
        }
        return std::string();
    }
};


}   //  namespace


void add_tests_RockSmashRoute(UnitTestDatabase& database){
    database.add<Test_RockSmashRoute>();
}



}
}
}
