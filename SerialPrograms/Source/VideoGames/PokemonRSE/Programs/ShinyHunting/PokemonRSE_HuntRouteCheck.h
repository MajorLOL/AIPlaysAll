/*  Pokemon RSE Hunt Route Check
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  For the unit tests of the hunts that walk by themselves in Emerald: walks
 *  their legs over a small drawing of the ground.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_HuntRouteCheck_H
#define PokemonAutomation_PokemonRSE_HuntRouteCheck_H

#include <string>
#include <vector>
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryScript.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


//  A part of a map, from its tile (x, y): '.' is free, 'W' a warp (a cave
//  entrance, a ladder, the mat of an exit), '#' and outside of it a wall. The
//  other letters are for the test: things that stand in the way.
struct RouteGround{
    int x;
    int y;
    std::vector<std::string> rows;

    char at(int px, int py) const{
        const int row = py - y;
        const int column = px - x;
        if (row < 0 || row >= (int)rows.size() || column < 0 || column >= (int)rows[(size_t)row].size()){
            return '#';
        }
        return rows[(size_t)row][(size_t)column];
    }
};

struct RouteTile{
    std::string map;
    int x;
    int y;

    bool operator==(const RouteTile&) const = default;
    std::string text() const{
        return map + " (" + std::to_string(x) + ", " + std::to_string(y) + ")";
    }
};

inline int route_dx(DpadPosition d){ return d == DPAD_RIGHT ? 1 : d == DPAD_LEFT ? -1 : 0; }
inline int route_dy(DpadPosition d){ return d == DPAD_DOWN ? 1 : d == DPAD_UP ? -1 : 0; }

inline RouteTile route_leg_start(const PokemonFRLG::StoryScript& script, const PokemonFRLG::StoryLeg& leg){
    return RouteTile{script.map_names[leg.start_map], leg.start_x, leg.start_y};
}

//  The steps of a leg from "at", which is its end afterwards. Returns what is
//  wrong, or nothing.
inline std::string walk_route_leg(
    const PokemonFRLG::StoryScript& script, const PokemonFRLG::StoryLeg& leg,
    const RouteGround& ground, RouteTile& at
){
    const std::string name = leg.name;
    if (leg.first_run + leg.run_count > script.run_count){
        return name + ": runs that are not there";
    }
    const RouteTile start = route_leg_start(script, leg);
    if (!(start == at)){
        return name + " starts on " + start.text() + ", the player is on " + at.text();
    }
    int steps = 0;
    for (uint16_t r = 0; r < leg.run_count; r++){
        const PokemonFRLG::StoryRun& run = script.leg_runs(leg)[r];
        for (int k = 0; k < run.count; k++){
            at.x += route_dx(run.direction);
            at.y += route_dy(run.direction);
            steps++;
            const bool last = r + 1 == leg.run_count && k + 1 == run.count;
            const char tile = ground.at(at.x, at.y);
            const bool warp = last && leg.end == PokemonFRLG::LegEnd::WARP_STEP;
            if (tile != (warp ? 'W' : '.')){
                return name + ": step " + std::to_string(steps) + " goes to " + at.text() + " (" + tile + ")";
            }
        }
    }
    return std::string();
}


}
}
}
#endif
