/*  Sinnoh Story Generator: Diamond and Pearl, Crasher Wake, to Celestic Town
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_diamond_05(Story& s){
    s.checkpoint("05.01", "Down Route 214");
    s.go({"ROUTE_214_GATE_TO_VEILSTONE_CITY", "ROUTE_214"});
    s.beat({0, 2, 6, 7, 1});
    s.mend();
    s.checkpoint("05.02", "Along the beach of Route 213 to Pastoria City");
    s.go({"VALOR_LAKEFRONT", "ROUTE_213", "GRAND_LAKE_ROUTE_213_LOBBY"});
    s.warp(1);
    s.beat({5, 4, 6});
    s.item(22);
    s.beat(7);
    s.go({"ROUTE_213_GATE_TO_PASTORIA_CITY", "PASTORIA_CITY"});
    s.teach_fighter("TM40", {"PIPLUP"});                //  Aerial Ace
    s.visit_center("PASTORIA_CITY_POKECENTER_1F");
    s.checkpoint("05.03", "Training for Crasher Wake");
    s.visit_mart("PASTORIA_CITY_MART", {{"SUPER_POTION", 10}});
    s.go({"ROUTE_213_GATE_TO_PASTORIA_CITY", "ROUTE_213"});
    s.train("Crasher Wake", {"ROUTE_213_GATE_TO_PASTORIA_CITY", "PASTORIA_CITY", "PASTORIA_CITY_POKECENTER_1F"});
    s.go({"ROUTE_213_GATE_TO_PASTORIA_CITY", "PASTORIA_CITY"});
    s.visit_center("PASTORIA_CITY_POKECENTER_1F");
    s.checkpoint("05.04", "Pastoria Gym");
    s.go("PASTORIA_CITY_GYM");
    s.stand_by(0);
    s.mend();
    s.checkpoint("05.05", "The Fen Badge: Crasher Wake");
    s.talk(0);
    s.expect_badge(3);
    s.expect_beaten(316);
    s.go("PASTORIA_CITY");
    s.visit_center("PASTORIA_CITY_POKECENTER_1F");
    s.checkpoint("05.06", "The Grunt with the bomb, and the rival");
    s.talk(21);
    s.talk(21);
    s.expect_rival_beaten(473);
    s.visit_center("PASTORIA_CITY_POKECENTER_1F");
    s.checkpoint("05.07", "After the Grunt to Valor Lakefront: the medicine for the Psyduck");
    s.go({"ROUTE_213_GATE_TO_PASTORIA_CITY", "ROUTE_213"});
    s.talk(30);
    s.go("GRAND_LAKE_ROUTE_213_LOBBY");
    s.warp(0);
    s.go("VALOR_LAKEFRONT");
    s.talk(5);
    s.talk(5);
    s.expect_beaten(847);
    s.talk(0);                                          //  Cynthia
    s.expect_item("SECRETPOTION");
    s.go({"ROUTE_214", "ROUTE_214_GATE_TO_VEILSTONE_CITY", "VEILSTONE_CITY"});
    s.go("VEILSTONE_STORE_1F");
    s.shop(4, {{"HYPER_POTION", 8}, {"REVIVE", 3}});
    s.go("VEILSTONE_CITY");
    s.visit_center("VEILSTONE_CITY_POKECENTER_1F");
    s.checkpoint("05.08", "The Psyduck of Route 210");
    s.go({"ROUTE_215_GATE_TO_VEILSTONE_CITY", "ROUTE_215", "ROUTE_210_SOUTH"});
    s.talk(19);
    s.expect_item("OLD_CHARM");
    s.item(22);
    s.beat({0, 1, 4});
    s.mend();
    s.checkpoint("05.09", "Over the bridge of Route 210");
    s.go("ROUTE_210_NORTH");
    s.beat({2, 1, 8, 0});
    s.mend();
    s.checkpoint("05.10", "Through the fog to Celestic Town");
    s.beat({10, 3, 6, 9});
    s.go("CELESTIC_TOWN");
    s.visit_center("CELESTIC_TOWN_POKECENTER_1F");
    s.checkpoint("05.11", "A Grunt at the ruins of Celestic Town: Surf");
    s.talk(2);
    s.expect_beaten(416);
    s.go("CELESTIC_TOWN_CAVE");
    s.check(9, 2);                                      //  The wall painting
    s.expect_item("HM03");
    s.go("CELESTIC_TOWN");
    s.teach("HM03", "BIBAREL");
    s.teach_fighter("HM03", {"PIPLUP"});
    s.visit_center("CELESTIC_TOWN_POKECENTER_1F");
    s.checkpoint("05.12", "Training for Fantina");
    s.go("ROUTE_210_NORTH");
    s.train("Fantina", {"CELESTIC_TOWN", "CELESTIC_TOWN_POKECENTER_1F"});
    s.go("CELESTIC_TOWN");
    s.visit_center("CELESTIC_TOWN_POKECENTER_1F");
}


}
}
