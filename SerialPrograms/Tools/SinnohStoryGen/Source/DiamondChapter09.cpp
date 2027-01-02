/*  Sinnoh Story Generator: Diamond and Pearl, To Sunyshore City, and Volkner
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_diamond_09(Story& s){
    s.checkpoint("09.01", "Down Mt. Coronet to Hearthome City");
    s.go({
        "MT_CORONET_6F", "MT_CORONET_5F", "MT_CORONET_4F_ROOM_3", "MT_CORONET_OUTSIDE_NORTH", "MT_CORONET_4F_ROOMS_1_AND_2",
        "MT_CORONET_OUTSIDE_SOUTH", "MT_CORONET_3F", "MT_CORONET_2F",
    });
    s.warp(3);
    s.go({"MT_CORONET_1F_SOUTH", "ROUTE_208", "ROUTE_208_GATE_TO_HEARTHOME_CITY", "HEARTHOME_CITY"});
    s.visit_center("HEARTHOME_CITY_POKECENTER_1F");
    s.checkpoint("09.02", "To Veilstone City, and shopping for the Pokemon League");
    s.go({"ROUTE_209_GATE_TO_HEARTHOME_CITY", "ROUTE_209", "SOLACEON_TOWN"});
    s.visit_center("SOLACEON_TOWN_POKECENTER_1F");
    s.go({"ROUTE_210_SOUTH", "ROUTE_215", "ROUTE_215_GATE_TO_VEILSTONE_CITY", "VEILSTONE_CITY"});
    s.visit_center("VEILSTONE_CITY_POKECENTER_1F");
    s.go({"VEILSTONE_STORE_1F", "VEILSTONE_STORE_2F"});
    s.shop(4, {{"X_ATTACK", 5}, {"X_SPECIAL", 5}, {"X_SPEED", 5}, {"X_SP__DEF", 5}});
    s.go({"VEILSTONE_STORE_1F", "VEILSTONE_CITY"});
    s.checkpoint("09.03", "Down Route 214 to Valor Lakefront");
    s.go({"ROUTE_214_GATE_TO_VEILSTONE_CITY", "ROUTE_214"});
    s.item(17);                                         //  A Rare Candy
    s.go("VALOR_LAKEFRONT");
    s.checkpoint("09.04", "The anglers of Route 222");
    s.go("ROUTE_222");
    s.beat({6, 1, 2, 4, 0});
    s.mend();
    s.checkpoint("09.05", "Over the beach to Sunyshore City");
    s.beat({3, 9, 10, 5, 7});
    s.go({"ROUTE_222_GATE_TO_SUNYSHORE_CITY", "SUNYSHORE_CITY"});
    s.visit_center("SUNYSHORE_CITY_POKECENTER_1F");
    s.checkpoint("09.06", "The lighthouse of Sunyshore City, and training for Volkner");
    s.warp(10);                                         //  The lift of the lighthouse
    s.talk(2);                                          //  Volkner goes back to his Gym
    s.warp(0);
    s.talk(18);                                         //  And Flint leaves its door
    s.visit_mart("SUNYSHORE_CITY_MART", {{"HYPER_POTION", 8}, {"REVIVE", 5}, {"FULL_HEAL", 4}});
    s.go({"ROUTE_222_GATE_TO_SUNYSHORE_CITY", "ROUTE_222"});
    s.train("Volkner", {"ROUTE_222_GATE_TO_SUNYSHORE_CITY", "SUNYSHORE_CITY", "SUNYSHORE_CITY_POKECENTER_1F"});
    s.go({"ROUTE_222_GATE_TO_SUNYSHORE_CITY", "SUNYSHORE_CITY"});
    s.visit_center("SUNYSHORE_CITY_POKECENTER_1F");
    s.checkpoint("09.07", "Sunyshore Gym: the bridges on the gears");
    s.go({"SUNYSHORE_CITY_GYM_ROOM_1", "SUNYSHORE_CITY_GYM_ROOM_2", "SUNYSHORE_CITY_GYM_ROOM_3"});
    s.stand_by(0);
    s.mend();
    s.checkpoint("09.08", "The Beacon Badge: Volkner");
    s.talk(0);
    s.expect_badge(7);
    s.expect_beaten(320);
    s.go({"SUNYSHORE_CITY_GYM_ROOM_2", "SUNYSHORE_CITY_GYM_ROOM_1", "SUNYSHORE_CITY"});
    s.trigger(8);                                       //  Jasmine gives Waterfall
    s.expect_item("HM07");
    s.teach("HM07", "BIBAREL");
    s.visit_center("SUNYSHORE_CITY_POKECENTER_1F");
}


}
}
