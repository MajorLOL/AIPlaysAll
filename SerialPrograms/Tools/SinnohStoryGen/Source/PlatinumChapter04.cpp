/*  Sinnoh Story Generator: Platinum, Maylene and the warehouse of Veilstone City
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_platinum_04(Story& s){
    s.checkpoint("04.01", "Route 209 to Solaceon Town");
    s.go({"ROUTE_209_GATE_TO_HEARTHOME_CITY", "ROUTE_209"});
    s.beat({0, 1, 5, 2, 7});
    s.go("SOLACEON_TOWN");
    s.trigger(12);                                      //  The rival runs past
    s.visit_center("SOLACEON_TOWN_POKECENTER_1F");
    s.checkpoint("04.02", "Route 210, up to the Psyduck");
    s.visit_mart("SOLACEON_TOWN_MART", {{"SUPER_POTION", 8}, {"REPEL", 3}});
    s.go("ROUTE_210_SOUTH");
    s.beat({24, 8, 7});
    s.go("ROUTE_215");
    s.mend();
    s.checkpoint("04.03", "Route 215 to Veilstone City");
    s.beat(4);
    s.item(21);
    s.beat({0, 1, 2, 5});
    s.go({"ROUTE_215_GATE_TO_VEILSTONE_CITY", "VEILSTONE_CITY"});
    s.visit_center("VEILSTONE_CITY_POKECENTER_1F");
    s.checkpoint("04.04", "Shopping and training for Maylene");
    s.go("VEILSTONE_STORE_1F");
    s.shop(4, {{"HYPER_POTION", 10}, {"REVIVE", 5}});
    s.go("VEILSTONE_STORE_2F");
    s.shop(4, {{"X_ATTACK", 5}, {"X_SPECIAL", 5}, {"X_SPEED", 5}, {"X_SP_DEF", 5}});
    s.go({"VEILSTONE_STORE_1F", "VEILSTONE_CITY"});
    s.go({"ROUTE_214_GATE_TO_VEILSTONE_CITY", "ROUTE_214"});
    s.train("Maylene", {"ROUTE_214_GATE_TO_VEILSTONE_CITY", "VEILSTONE_CITY", "VEILSTONE_CITY_POKECENTER_1F"});
    s.go({"ROUTE_214_GATE_TO_VEILSTONE_CITY", "VEILSTONE_CITY"});
    s.visit_center("VEILSTONE_CITY_POKECENTER_1F");
    s.checkpoint("04.05", "Veilstone Gym");
    s.go("VEILSTONE_CITY_GYM");
    s.stand_by(0);
    s.mend();
    s.checkpoint("04.06", "The Cobble Badge: Maylene");
    s.talk(0);
    s.expect_badge(2);
    s.go("VEILSTONE_CITY");
    s.visit_center("VEILSTONE_CITY_POKECENTER_1F");
    s.checkpoint("04.07", "Two Grunts at the warehouse, with a partner");
    s.talk(6);
    s.expect_beaten(848);
    s.go("VEILSTONE_CITY");
    s.visit_center("VEILSTONE_CITY_POKECENTER_1F");
}


}
}
