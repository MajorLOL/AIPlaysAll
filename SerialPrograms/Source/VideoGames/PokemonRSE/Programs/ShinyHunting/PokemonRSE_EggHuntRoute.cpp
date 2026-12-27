/*  Pokemon RSE Egg Hunt Route
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <string>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "PokemonRSE_HuntRouteCheck.h"
#include "PokemonRSE_EggHuntRoute.h"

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
    "Route 117",
    "Lavaridge Town",
};
constexpr uint16_t ROUTE_117 = 0;
constexpr uint16_t LAVARIDGE = 1;

constexpr StoryRun RUNS[] = {
    {DPAD_LEFT, 3, RunKind::WALK},      //  0
    {DPAD_RIGHT, 3, RunKind::WALK},     //  1
    {DPAD_UP, 7, RunKind::WALK},
    {DPAD_LEFT, 2, RunKind::WALK},
    {DPAD_LEFT, 1, RunKind::WALK},      //  4
    {DPAD_UP, 1, RunKind::WALK},
    {DPAD_LEFT, 1, RunKind::WALK},      //  6
    {DPAD_DOWN, 7, RunKind::WALK},
    {DPAD_LEFT, 3, RunKind::WALK},
    {DPAD_RIGHT, 2, RunKind::WALK},     //  9
    {DPAD_DOWN, 7, RunKind::WALK},
    {DPAD_LEFT, 3, RunKind::WALK},
    {DPAD_DOWN, 1, RunKind::WALK},      //  12
    {DPAD_RIGHT, 3, RunKind::WALK},
    {DPAD_DOWN, 7, RunKind::WALK},
    {DPAD_LEFT, 3, RunKind::WALK},
    {DPAD_DOWN, 2, RunKind::WALK},      //  16
    {DPAD_RIGHT, 4, RunKind::WALK},
    {DPAD_DOWN, 7, RunKind::WALK},
    {DPAD_LEFT, 5, RunKind::WALK},
};

constexpr MapPreview NO_PICTURE = MapPreview::NONE;

//  In the order of EggHuntLeg.
constexpr StoryLeg LEGS[] = {
    {"EggDoorToPath", 0, 1, DPAD_NONE, DPAD_NONE, DPAD_LEFT, LegEnd::INTERACT, false, false, NO_PICTURE, true, ROUTE_117, 51, 6},
    {"EggLineToPath", 1, 3, DPAD_NONE, DPAD_NONE, DPAD_LEFT, LegEnd::INTERACT, false, false, NO_PICTURE, true, ROUTE_117, 47, 13},
    {"EggPathToFence", 4, 2, DPAD_NONE, DPAD_NONE, DPAD_UP, LegEnd::INTERACT, false, false, NO_PICTURE, true, ROUTE_117, 48, 6},
    {"EggDoorToLine", 6, 3, DPAD_NONE, DPAD_NONE, DPAD_NONE, LegEnd::STOP, false, false, NO_PICTURE, true, ROUTE_117, 51, 6},
    {"EggPathToLine", 9, 3, DPAD_NONE, DPAD_NONE, DPAD_NONE, LegEnd::STOP, false, false, NO_PICTURE, true, ROUTE_117, 48, 6},
    {"EggFenceToLine", 12, 4, DPAD_NONE, DPAD_NONE, DPAD_NONE, LegEnd::STOP, false, false, NO_PICTURE, true, ROUTE_117, 47, 5},
    {"EggWomanToLine", 16, 4, DPAD_NONE, DPAD_NONE, DPAD_NONE, LegEnd::STOP, false, false, NO_PICTURE, true, LAVARIDGE, 4, 8},
};


}   //  namespace



const StoryScript& egg_hunt_script(){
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

int egg_hunt_line_steps(EggHuntPlace place){
    return place == EggHuntPlace::DAY_CARE ? 10 : 14;
}



//  ---------------------------------------------------------------- the tests

namespace{


//  'M': the two places of the Day-Care Man. 'G': where the girl beside the
//  path walks around. 'T': the trainers beside it, 't': the tiles they look at.
const RouteGround& ground_117(){
    static const RouteGround ret{42, 3, {
        "......####..#...",
        ".....M####......",
        "#####.###W########",
        "TT...M............",
        "tt................",
        "..................",
        "#####GGG..........",
        "#####GGG..........",
        "######GG..........",
        "######.#..........",
        "...##...........##",
        "...##........#####",
    }};
    return ret;
}
//  'P': people who stand still. 'O': the old woman. 'G': where the twin walks.
const RouteGround& ground_lavaridge(){
    static const RouteGround ret{0, 6, {
        "#########W####....##",
        "##..O...P...........",
        "##...P.......#......",
        "##..................",
        "##..................",
        "##........G.........",
        "########..G.........",
        "########..G########.",
        "########..G#########",
        "##..#W##..G#W###W###",
        "##....P.......#....#",
        "###...............##",
        "####..............##",
        "####################",
    }};
    return ret;
}

class Test_EggHuntRoute : public UnitTest{
public:
    Test_EggHuntRoute()
        : UnitTest("PokemonRSE::egg_hunt_script() - the walks fit the ground")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using Leg = EggHuntLeg;
        const RouteTile line_117{"Route 117", 47, 13};
        const RouteTile path{"Route 117", 48, 6};
        const RouteTile fence{"Route 117", 47, 5};
        std::string error;
        const auto check = [&](Leg leg, const RouteGround& ground, const RouteTile& end, char ahead){
            const StoryScript& script = egg_hunt_script();
            const StoryLeg& data = script.leg((int32_t)leg);
            RouteTile at = route_leg_start(script, data);
            std::string wrong = walk_route_leg(script, data, ground, at);
            if (wrong.empty() && !(at == end)){
                wrong = std::string(data.name) + " ends on " + at.text() + " instead of " + end.text();
            }
            if (wrong.empty() && (ahead != 0) != (data.end == LegEnd::INTERACT)){
                wrong = std::string(data.name) + ": the end does not fit";
            }
            if (wrong.empty() && ahead != 0 &&
                ground.at(at.x + route_dx(data.face), at.y + route_dy(data.face)) != ahead
            ){
                wrong = std::string(data.name) + ": nobody in front of " + at.text();
            }
            if (error.empty()){
                error = wrong;
            }
        };
        check(Leg::DOOR_TO_PATH, ground_117(), path, 'M');
        check(Leg::LINE_TO_PATH, ground_117(), path, 'M');
        //  (He stands behind the fence then, so the path is free.)
        RouteGround free_path = ground_117();
        free_path.rows[3][5] = '.';
        check(Leg::PATH_TO_FENCE, free_path, fence, 'M');
        check(Leg::FENCE_TO_LINE, free_path, line_117, 0);
        check(Leg::DOOR_TO_LINE, ground_117(), line_117, 0);
        check(Leg::PATH_TO_LINE, ground_117(), line_117, 0);
        check(Leg::WOMAN_TO_LINE, ground_lavaridge(), RouteTile{"Lavaridge Town", 3, 17}, 0);

        for (EggHuntPlace place : {EggHuntPlace::DAY_CARE, EggHuntPlace::LAVARIDGE}){
            const bool day_care = place == EggHuntPlace::DAY_CARE;
            const RouteGround& ground = day_care ? ground_117() : ground_lavaridge();
            const int x = day_care ? 47 : 3;
            const int y = day_care ? 13 : 17;
            const int steps = egg_hunt_line_steps(place);
            bool fits = ground.at(x - 1, y) == '#' && ground.at(x + steps + 1, y) == '#';
            for (int k = 0; k <= steps; k++){
                fits = fits && ground.at(x + k, y) == '.';
            }
            if (!fits && error.empty()){
                error = std::string(day_care ? "Route 117" : "Lavaridge Town") + ": the line has no wall at both ends";
            }
        }
        if (!error.empty()){
            return error;
        }
        return true;
    }
};


}   //  namespace


void add_tests_EggHuntRoute(UnitTestDatabase& database){
    database.add<Test_EggHuntRoute>();
}



}
}
}
