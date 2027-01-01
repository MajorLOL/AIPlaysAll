/*  Sinnoh Story Generator: chapter 07, the three lakes and Candice
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_chapter_07(Story& s){
    s.checkpoint("07.01", "Lake Valor: Commander Saturn");
    s.fly("PASTORIA_CITY");
    s.visit_center("PASTORIA_CITY_POKECENTER_1F");
    s.go({"ROUTE_213_GATE_TO_PASTORIA_CITY", "ROUTE_213", "GRAND_LAKE_ROUTE_213_LOBBY"});
    s.warp(0);
    s.go({"VALOR_LAKEFRONT", "LAKE_VALOR_DRAINED", "VALOR_CAVERN"});
    s.talk(1);
    s.go({"LAKE_VALOR_DRAINED", "VALOR_LAKEFRONT"});
    s.expect_beaten(408);

    s.checkpoint("07.02", "Lake Verity: Commander Mars");
    s.fly("TWINLEAF_TOWN");
    s.go("TWINLEAF_TOWN_PLAYER_HOUSE_1F");
    s.talk(0);                                          //  Mom heals
    s.go({"TWINLEAF_TOWN", "ROUTE_201", "VERITY_LAKEFRONT", "LAKE_VERITY"});
    s.talk(7);
    s.go("VERITY_LAKEFRONT");
    s.expect_beaten(405);

    s.checkpoint("07.03", "Through Mt. Coronet to Route 217: Rock Climb");
    s.fly("CELESTIC_TOWN");
    s.visit_center("CELESTIC_TOWN_POKECENTER_1F");
    s.go({
        "ROUTE_211_EAST", "MT_CORONET_1F_NORTH_ROOM_1", "MT_CORONET_B1F", "MT_CORONET_1F_NORTH_ROOM_2", "ROUTE_216",
        "ROUTE_217",
    });
    s.item(10);
    s.expect_item("HM08");
    s.go({"ACUITY_LAKEFRONT", "SNOWPOINT_CITY"});
    s.visit_center("SNOWPOINT_CITY_POKECENTER_1F");

    s.checkpoint("07.04", "Snowpoint Gym: Candice");
    s.go("SNOWPOINT_CITY_GYM");
    s.talk(0);
    s.expect_badge(6);
    s.go("SNOWPOINT_CITY");
    s.visit_center("SNOWPOINT_CITY_POKECENTER_1F");
    s.expect_beaten(319);

    s.checkpoint("07.05", "Lake Acuity: Jupiter and Barry");
    s.go({"ACUITY_LAKEFRONT", "LAKE_ACUITY"});
    s.go("ACUITY_LAKEFRONT");
}


}
}
