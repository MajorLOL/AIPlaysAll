/*  Sinnoh Story Generator: chapter 04, Wake, to Celestic Town
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_chapter_04(Story& s){
    s.checkpoint("04.01", "The warehouse of Veilstone City with Dawn: Fly");
    s.talk(6);
    s.go("VEILSTONE_CITY_GALACTIC_WAREHOUSE");
    s.item(2);
    s.expect_item("HM02");
    s.go("VEILSTONE_CITY");
    s.visit_center("VEILSTONE_CITY_POKECENTER_1F");
    s.expect_beaten(848);
    s.expect_beaten(849);

    s.checkpoint("04.02", "Route 214, Valor Lakefront and Route 213 to Pastoria City");
    s.go({
        "ROUTE_214_GATE_TO_VEILSTONE_CITY", "ROUTE_214", "VALOR_LAKEFRONT", "ROUTE_213", "GRAND_LAKE_ROUTE_213_LOBBY",
    });
    s.warp(1);
    s.go({"ROUTE_213_GATE_TO_PASTORIA_CITY", "PASTORIA_CITY"});
    s.visit_center("PASTORIA_CITY_POKECENTER_1F");

    s.checkpoint("04.03", "Pastoria Gym: Wake");
    s.go("PASTORIA_CITY_GYM");
    s.talk(0);
    s.expect_badge(3);
    s.go("PASTORIA_CITY");
    s.visit_center("PASTORIA_CITY_POKECENTER_1F");
    s.expect_beaten(316);

    s.checkpoint("04.04", "After the Grunt to Valor Lakefront: the Secret Medicine");
    s.talk(21);
    s.talk(21);
    s.go({"ROUTE_213_GATE_TO_PASTORIA_CITY", "ROUTE_213"});
    s.talk(30);
    s.go("GRAND_LAKE_ROUTE_213_LOBBY");
    s.warp(0);
    s.go("VALOR_LAKEFRONT");
    s.talk(5);
    s.talk(5);
    s.talk(0);                                          //  Cynthia
    s.expect_item("SECRETPOTION");
    s.fly("SOLACEON_TOWN");
    s.visit_center("SOLACEON_TOWN_POKECENTER_1F");
    s.expect_rival_beaten(473);
    s.expect_beaten(847);

    s.checkpoint("04.05", "The Psyduck of Route 210, to Celestic Town");
    s.go("ROUTE_210_SOUTH");
    s.talk(19);
    s.expect_item("OLD_CHARM");
    s.go({"ROUTE_210_NORTH", "CELESTIC_TOWN"});
    s.visit_center("CELESTIC_TOWN_POKECENTER_1F");

    s.checkpoint("04.06", "The ruins of Celestic Town: Surf");
    s.talk(2);
    s.go("CELESTIC_TOWN_CAVE");
    s.check(9, 2);
    s.expect_item("HM03");
    s.go("CELESTIC_TOWN");
    s.expect_beaten(416);
}


}
}
