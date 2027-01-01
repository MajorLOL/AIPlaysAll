/*  Sinnoh Story Generator: chapter 06, Byron and the library
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_chapter_06(Story& s){
    s.checkpoint("06.01", "Route 218 to Canalave City: Barry");
    s.fly("JUBILIFE_CITY");
    s.go({"ROUTE_218_GATE_TO_JUBILIFE_CITY", "ROUTE_218", "ROUTE_218_GATE_TO_CANALAVE_CITY", "CANALAVE_CITY"});
    s.visit_center("CANALAVE_CITY_POKECENTER_1F");
    s.trigger(2);                                       //  Barry on the bridge
    s.visit_center("CANALAVE_CITY_POKECENTER_1F");
    s.expect_rival_beaten(476);

    s.checkpoint("06.02", "Canalave Gym: Byron");
    s.go("CANALAVE_CITY_GYM");
    s.talk(4);
    s.expect_badge(5);
    s.go("CANALAVE_CITY");
    s.visit_center("CANALAVE_CITY_POKECENTER_1F");
    s.expect_beaten(250);

    s.checkpoint("06.03", "The library of Canalave City: the three lakes");
    s.go({"CANALAVE_LIBRARY_1F", "CANALAVE_LIBRARY_2F", "CANALAVE_LIBRARY_3F"});
    s.go({"CANALAVE_LIBRARY_2F", "CANALAVE_LIBRARY_1F", "CANALAVE_CITY"});
    s.visit_center("CANALAVE_CITY_POKECENTER_1F");
}


}
}
