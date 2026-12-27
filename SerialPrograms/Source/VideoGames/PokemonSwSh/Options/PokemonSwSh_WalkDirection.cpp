/*  Walk Direction
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "PokemonSwSh_WalkDirection.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


const EnumDropdownDatabase<WalkDirection>& WalkDirection_Database(){
    static const EnumDropdownDatabase<WalkDirection> database({
        {WalkDirection::UP,         "up",           "Up"},
        {WalkDirection::UP_RIGHT,   "up-right",     "Up and right"},
        {WalkDirection::RIGHT,      "right",        "Right"},
        {WalkDirection::DOWN_RIGHT, "down-right",   "Down and right"},
        {WalkDirection::DOWN,       "down",         "Down"},
        {WalkDirection::DOWN_LEFT,  "down-left",    "Down and left"},
        {WalkDirection::LEFT,       "left",         "Left"},
        {WalkDirection::UP_LEFT,    "up-left",      "Up and left"},
    });
    return database;
}

JoystickPosition walk_direction_to_stick(WalkDirection direction){
    switch (direction){
    case WalkDirection::UP:         return { 0, +1};
    case WalkDirection::UP_RIGHT:   return {+1, +1};
    case WalkDirection::RIGHT:      return {+1,  0};
    case WalkDirection::DOWN_RIGHT: return {+1, -1};
    case WalkDirection::DOWN:       return { 0, -1};
    case WalkDirection::DOWN_LEFT:  return {-1, -1};
    case WalkDirection::LEFT:       return {-1,  0};
    case WalkDirection::UP_LEFT:    return {-1, +1};
    }
    return {0, 0};
}



}
}
}
