/*  Sinnoh Story Generator: Platinum, Volkner, Victory Road and the Pokemon League
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_platinum_10(Story& s){
    s.checkpoint("10.01", "The lighthouse of Sunyshore City, and training for Volkner");
    s.warp(10);                                         //  The lift of the lighthouse
    s.talk(2);                                          //  Volkner goes back to his Gym
    s.warp(0);
    s.talk(18);                                         //  And Flint leaves its door
    s.visit_mart("SUNYSHORE_CITY_MART", {{"HYPER_POTION", 10}, {"REVIVE", 5}, {"FULL_HEAL", 4}});
    s.go({"ROUTE_222_GATE_TO_SUNYSHORE_CITY", "ROUTE_222"});
    s.train("Volkner", {"ROUTE_222_GATE_TO_SUNYSHORE_CITY", "SUNYSHORE_CITY", "SUNYSHORE_CITY_POKECENTER_1F"});
    s.go({"ROUTE_222_GATE_TO_SUNYSHORE_CITY", "SUNYSHORE_CITY"});
    s.visit_center("SUNYSHORE_CITY_POKECENTER_1F");
    s.checkpoint("10.02", "Sunyshore Gym: the bridges on the gears");
    s.go({"SUNYSHORE_CITY_GYM_ROOM_1", "SUNYSHORE_CITY_GYM_ROOM_2", "SUNYSHORE_CITY_GYM_ROOM_3"});
    s.stand_by(0);
    s.mend();
    s.checkpoint("10.03", "The Beacon Badge: Volkner");
    s.talk(0);
    s.expect_badge(7);
    s.go({"SUNYSHORE_CITY_GYM_ROOM_2", "SUNYSHORE_CITY_GYM_ROOM_1", "SUNYSHORE_CITY"});
    s.trigger(8);                                       //  Jasmine gives Waterfall
    s.expect_item("HM07");
    s.teach("HM07", "BIBAREL");
    s.visit_center("SUNYSHORE_CITY_POKECENTER_1F");
    s.checkpoint("10.04", "Over the water of Route 223");
    s.go("ROUTE_223");
    s.beat({6, 14});
    s.item(17);                                         //  A Rare Candy
    s.go("POKEMON_LEAGUE");
    s.visit_center("POKEMON_LEAGUE_SOUTH_POKECENTER_1F");
    s.checkpoint("10.05", "Training in Victory Road for the Pokemon League");
    s.go("VICTORY_ROAD_1F");
    s.train("The Pokemon League", {"POKEMON_LEAGUE", "POKEMON_LEAGUE_SOUTH_POKECENTER_1F"});
    s.go("POKEMON_LEAGUE");
    s.visit_center("POKEMON_LEAGUE_SOUTH_POKECENTER_1F");
    s.checkpoint("10.06", "Victory Road: the boulders");
    s.go("VICTORY_ROAD_1F");
    s.beat({8, 5});
    s.warp(0);
    s.walk(5, 30);
    s.walk(9, 37);
    s.walk(19, 37);
    s.warp(1);
    s.beat(6);
    s.warp(2);
    s.mend();
    s.checkpoint("10.07", "Victory Road: the water");
    s.beat({4, 3, 5});
    s.warp(2);
    s.beat({9, 10});
    s.warp(8);
    s.visit_center("POKEMON_LEAGUE_NORTH_POKECENTER_1F");
    s.checkpoint("10.08", "The Pokemon League: the rival");
    s.go("POKEMON_LEAGUE_NORTH_POKECENTER_1F");
    s.trigger(4);
    s.shop(1, {{"FULL_RESTORE", 20}, {"REVIVE", 10}, {"HYPER_POTION", 10}});
    s.use_on_fighter("RARE_CANDY", 2);                  //  Of Routes 214 and 223
    s.heal();
    s.talk(0);                                          //  The man at the door
    s.checkpoint("10.09", "The Pokemon League: Aaron");
    s.warp(0);
    s.warp(0);
    s.talk(0);
    s.expect_beaten(261);
    s.mend();
    s.checkpoint("10.10", "The Pokemon League: Bertha");
    s.warp(0);
    s.warp(0);
    s.talk(0);
    s.expect_beaten(262);
    s.mend();
    s.use_on_fighter("ELIXIR");
    s.checkpoint("10.11", "The Pokemon League: Flint");
    s.warp(0);
    s.warp(0);
    s.talk(0);
    s.expect_beaten(263);
    s.mend();
    s.use_on_fighter("MAX_ELIXIR");
    s.checkpoint("10.12", "The Pokemon League: Lucian");
    s.warp(0);
    s.warp(0);
    s.talk(0);
    s.expect_beaten(264);
    s.mend();
    s.use_on_fighter("MAX_ELIXIR");                     //  For Cynthia all PP have to be there
    s.checkpoint("10.13", "The Pokemon League: Cynthia, and the Hall of Fame");
    s.warp(0);
    s.warp(0);
    s.expect_beaten(267);
}


}
}
