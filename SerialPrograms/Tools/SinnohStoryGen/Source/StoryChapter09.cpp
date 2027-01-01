/*  Sinnoh Story Generator: chapter 09, the Pokemon League
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_chapter_09(Story& s){
    s.checkpoint("09.01", "Route 223 to the Pokemon League");
    s.go({"ROUTE_223", "POKEMON_LEAGUE"});
    s.visit_center("POKEMON_LEAGUE_SOUTH_POKECENTER_1F");

    s.checkpoint("09.02", "Victory Road");
    s.go({"VICTORY_ROAD_1F", "VICTORY_ROAD_2F"});
    //  In parts: the boulders of the whole floor at once are too many to try.
    s.walk(15, 30);
    s.walk(9, 37);
    s.warp(1);
    s.go("VICTORY_ROAD_B1F");
    s.warp(2);
    s.warp(8);

    s.checkpoint("09.03", "The Pokemon League: Barry");
    s.go("POKEMON_LEAGUE_NORTH_POKECENTER_1F");
    s.heal();
    s.trigger(4);
    s.heal();
    s.expect_rival_beaten(479);

    s.checkpoint("09.04", "The Elite Four and Cynthia");
    s.talk(0);                                          //  The eight badges
    s.go({"POKEMON_LEAGUE_ELEVATOR_TO_AARON_ROOM", "POKEMON_LEAGUE_AARON_ROOM"});
    s.talk(0);
    s.go({"POKEMON_LEAGUE_ELEVATOR_TO_BERTHA_ROOM", "POKEMON_LEAGUE_BERTHA_ROOM"});
    s.talk(0);
    s.go({"POKEMON_LEAGUE_ELEVATOR_TO_FLINT_ROOM", "POKEMON_LEAGUE_FLINT_ROOM"});
    s.talk(0);
    s.go({"POKEMON_LEAGUE_ELEVATOR_TO_LUCIAN_ROOM", "POKEMON_LEAGUE_LUCIAN_ROOM"});
    s.talk(0);
    s.go("POKEMON_LEAGUE_ELEVATOR_TO_CHAMPION_ROOM");
    s.go("POKEMON_LEAGUE_CHAMPION_ROOM");               //  Cynthia, and on to the Hall of Fame
    s.expect_map("POKEMON_LEAGUE_HALL_OF_FAME");
    s.expect_beaten(261);
    s.expect_beaten(262);
    s.expect_beaten(263);
    s.expect_beaten(264);
    s.expect_beaten(267);
}


}
}
