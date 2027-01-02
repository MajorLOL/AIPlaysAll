/*  Sinnoh Story Generator: Diamond and Pearl, Victory Road and the Pokemon League
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_diamond_10(Story& s){
    s.checkpoint("10.01", "Over the water of Route 223");
    s.go("ROUTE_223");
    s.beat({6, 14});
    s.go("POKEMON_LEAGUE");
    s.visit_center("POKEMON_LEAGUE_SOUTH_POKECENTER_1F");
    s.checkpoint("10.02", "Training in Victory Road for the Pokemon League");
    s.go("VICTORY_ROAD_1F");
    s.train("The Pokemon League", {"POKEMON_LEAGUE", "POKEMON_LEAGUE_SOUTH_POKECENTER_1F"});
    s.go("POKEMON_LEAGUE");
    s.visit_center("POKEMON_LEAGUE_SOUTH_POKECENTER_1F");
    s.checkpoint("10.03", "Victory Road: the boulders");
    s.go("VICTORY_ROAD_1F");
    s.beat({8, 5});
    s.go("VICTORY_ROAD_2F");
    //  In parts: the boulders of the whole floor at once are too many to try.
    s.walk(15, 30);
    s.walk(9, 37);
    s.beat(6);
    s.warp(1);
    s.beat(6);
    s.mend();
    s.checkpoint("10.04", "Victory Road: the water");
    s.go("VICTORY_ROAD_B1F");
    s.beat(4);
    s.warp(1);
    s.item(0);                                          //  A Rare Candy
    s.go("VICTORY_ROAD_B1F");
    s.beat({3, 5});
    s.warp(2);
    s.beat({9, 10});
    s.warp(8);
    s.visit_center("POKEMON_LEAGUE_NORTH_POKECENTER_1F");
    s.checkpoint("10.05", "The Pokemon League: the rival");
    s.go("POKEMON_LEAGUE_NORTH_POKECENTER_1F");
    s.trigger(4);
    s.expect_rival_beaten(479);
    s.shop(1, {{"FULL_RESTORE", 20}, {"REVIVE", 10}, {"HYPER_POTION", 10}});
    s.use_on_fighter("RARE_CANDY", 2);                  //  Of Route 214 and Victory Road
    s.heal();
    s.talk(0);                                          //  The man at the door
    s.checkpoint("10.06", "The Pokemon League: Aaron");
    s.warp(0);
    s.warp(0);
    s.talk(0);
    s.expect_beaten(261);
    s.mend();
    s.checkpoint("10.07", "The Pokemon League: Bertha");
    s.warp(0);
    s.warp(0);
    s.talk(0);
    s.expect_beaten(262);
    s.mend();
    s.use_on_fighter("ELIXIR");
    s.checkpoint("10.08", "The Pokemon League: Flint");
    s.warp(0);
    s.warp(0);
    s.talk(0);
    s.expect_beaten(263);
    s.mend();
    s.use_on_fighter("ELIXIR");
    s.checkpoint("10.09", "The Pokemon League: Lucian");
    s.warp(0);
    s.warp(0);
    s.talk(0);
    s.expect_beaten(264);
    s.mend();
    s.use_on_fighter("MAX_ELIXIR");                     //  For Cynthia all PP have to be there
    s.checkpoint("10.10", "The Pokemon League: Cynthia, and the Hall of Fame");
    s.warp(0);
    s.warp(0);
    s.expect_beaten(267);
}


}
}
