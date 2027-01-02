/*  Sinnoh Story Generator: Diamond and Pearl, The Lost Tower, Maylene, and the warehouse
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_diamond_04(Story& s){
    s.checkpoint("04.01", "Route 209, and a second helper");
    s.go({"ROUTE_209_GATE_TO_HEARTHOME_CITY", "ROUTE_209"});
    s.catch_wild("BIBAREL");
    s.beat({0, 1, 5, 2, 7});
    s.mend();
    s.checkpoint("04.02", "The Lost Tower: Strength, and a strong move for the starter");
    s.go({"ROUTE_209_LOST_TOWER_1F", "ROUTE_209_LOST_TOWER_2F", "ROUTE_209_LOST_TOWER_3F", "ROUTE_209_LOST_TOWER_4F"});
    s.item(0);
    s.teach_fighter("TM27");                            //  Return
    s.go("ROUTE_209_LOST_TOWER_5F");
    s.talk(0);
    s.talk(1);
    s.expect_item("HM04");
    s.teach("HM04", "BIBAREL");
    s.go({
        "ROUTE_209_LOST_TOWER_4F", "ROUTE_209_LOST_TOWER_3F", "ROUTE_209_LOST_TOWER_2F", "ROUTE_209_LOST_TOWER_1F",
        "ROUTE_209",
    });
    s.go("SOLACEON_TOWN");
    s.visit_center("SOLACEON_TOWN_POKECENTER_1F");
    s.checkpoint("04.03", "Route 210, up to the Psyduck");
    s.visit_mart("SOLACEON_TOWN_MART", {{"SUPER_POTION", 8}, {"REPEL", 3}});
    s.go("ROUTE_210_SOUTH");
    s.beat({24, 8, 7});
    s.go("ROUTE_215");
    s.mend();
    s.checkpoint("04.04", "Route 215 to Veilstone City");
    s.beat(4);
    s.beat({0, 1, 2, 5});
    s.go({"ROUTE_215_GATE_TO_VEILSTONE_CITY", "VEILSTONE_CITY"});
    s.visit_center("VEILSTONE_CITY_POKECENTER_1F");
    s.checkpoint("04.05", "Shopping and training for Maylene");
    s.go("VEILSTONE_STORE_1F");
    s.shop(4, {{"HYPER_POTION", 6}, {"REVIVE", 5}});
    s.go("VEILSTONE_STORE_2F");
    s.shop(4, {{"X_ATTACK", 5}, {"X_SPECIAL", 5}, {"X_SPEED", 5}, {"X_SP__DEF", 5}});
    s.go({"VEILSTONE_STORE_1F", "VEILSTONE_CITY"});
    s.go({"ROUTE_214_GATE_TO_VEILSTONE_CITY", "ROUTE_214"});
    s.train("Maylene", {"ROUTE_214_GATE_TO_VEILSTONE_CITY", "VEILSTONE_CITY", "VEILSTONE_CITY_POKECENTER_1F"});
    s.go({"ROUTE_214_GATE_TO_VEILSTONE_CITY", "VEILSTONE_CITY"});
    s.visit_center("VEILSTONE_CITY_POKECENTER_1F");
    s.checkpoint("04.06", "Veilstone Gym");
    s.trigger(16);                                      //  Our counterpart, on the way to the Gym
    s.go("VEILSTONE_CITY_GYM");
    s.stand_by(0);
    s.mend();
    s.checkpoint("04.07", "The Cobble Badge: Maylene");
    s.talk(0);
    s.expect_badge(2);
    s.expect_beaten(317);
    s.go("VEILSTONE_CITY");
    s.visit_center("VEILSTONE_CITY_POKECENTER_1F");
    s.checkpoint("04.08", "Two Grunts at the warehouse, with a partner");
    s.talk(6);
    s.expect_beaten(848);
    s.expect_beaten(849);
    s.visit_center("VEILSTONE_CITY_POKECENTER_1F");
}


}
}
