/*  PokemonSwSh AutoStory: tests: onto the Rotom Bike
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cmath>
#include <format>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "PokemonSwSh_AutoStoryBike.h"
#include "PokemonSwSh_AutoStory_MadeUpGame.h"
#include "PokemonSwSh_AutoStory_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using namespace StoryTests;


namespace{


struct Place{
    const char* name;
    std::vector<Wall> walls = {};
    std::vector<Trigger> triggers = {};
};
std::vector<Place> places(){
    return {
        {.name = "an open field"},
        {.name = "a wall ahead", .walls = {{-9000, 100, 9000, 400}}},
        {.name = "a wall behind", .walls = {{-9000, -400, 9000, -100}}},
        {.name = "a way from west to east", .walls = {{-9000, 100, 9000, 400}, {-9000, -400, 9000, -100}}},
        {.name = "a wild Pokemon", .triggers = {{-9000, 600, 9000, 700, Showing::BATTLE}}},
        {.name = "a text", .triggers = {{-9000, 900, 9000, 1000, Showing::TEXT, 3}}},
    };
}

UnitTestResult check_get_on(CancellableScope& scope){
    for (const Place& place : places()){
        for (const bool on_bike : {false, true}){
            for (const double bike_speed : {1.4, 2.2}){
                for (const bool console : {false, true}){
                    MadeUpGame game(scope);
                    game.walls = place.walls;
                    game.triggers = place.triggers;
                    game.on_bike = on_bike;
                    game.bike_speed = bike_speed;
                    if (console){
                        game.like_a_console();
                    }
                    const StoryResult result = get_on_story_bike(game, 0);
                    //  It does not go far: there are things around it on the map.
                    if (result || !game.on_bike || game.showing != Showing::WORLD || std::hypot(game.x, game.y) > 7000){
                        return std::format(
                            "{}, {} at first, {} times as fast{}: {}, {} now, at {:.0f}, {:.0f}",
                            place.name, on_bike ? "on it" : "on foot", bike_speed, console ? ", console" : "",
                            text_of(result), game.on_bike ? "on it" : "on foot", game.x, game.y
                        );
                    }
                }
            }
        }
    }
    return true;
}

//  Nothing to compare: a guess, the other one the next time, and no failure.
UnitTestResult check_no_ground(CancellableScope& scope){
    MadeUpGame walled_in(scope);
    walled_in.walls = {
        {-300, 100, 300, 300}, {-300, -300, 300, -100}, {-300, -300, -100, 300}, {100, -300, 300, 300}
    };
    if (const StoryResult result = get_on_story_bike(walled_in, 90); result || !walled_in.on_bike){
        return std::format("between walls: {}, {}", text_of(result), walled_in.on_bike ? "on it" : "on foot");
    }
    MadeUpGame same_speed(scope);
    const StoryResult result = get_on_story_bike(same_speed, 90);
    if (result || !same_speed.on_bike || std::hypot(same_speed.x, same_speed.y) > 100){
        return std::format(
            "a bike that is no faster: {}, {}, at {:.0f}, {:.0f}", text_of(result),
            same_speed.on_bike ? "on it" : "on foot", same_speed.x, same_speed.y
        );
    }
    if (const StoryResult again = get_on_story_bike(same_speed, 90); again || !same_speed.on_bike){
        return "the second guess is the same: " + text_of(again);
    }
    return true;
}


}   //  namespace


void add_tests_AutoStoryBike(UnitTestDatabase& database){
    database.add<Test>("onto the bike", check_get_on);
    database.add<Test>("onto the bike without a look at the ground", check_no_ground);
}



}
}
}
