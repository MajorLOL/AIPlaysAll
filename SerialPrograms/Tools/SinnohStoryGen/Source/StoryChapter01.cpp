/*  Sinnoh Story Generator: chapter 01, Roark, to Floaroma Town
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_chapter_01(Story& s){
    s.checkpoint("01.01", "Jubilife to Barry");
    s.go("ROUTE_203");
    s.trigger(6);
    s.expect_rival_beaten(247);

    s.checkpoint("01.02", "Route 203 to Oreburgh");
    s.go({"OREBURGH_GATE_1F", "OREBURGH_CITY"});
    s.expect_item("HM06");
    s.trigger(3);                                       //  A man walks us to the Gym

    s.checkpoint("01.02b", "Oreburgh Center heal");
    s.visit_center("OREBURGH_CITY_POKECENTER_1F");

    s.checkpoint("01.03", "Oreburgh Mine to Roark");
    s.go({"OREBURGH_MINE_B1F", "OREBURGH_MINE_B2F"});
    s.talk(0);
    s.go({"OREBURGH_MINE_B1F", "OREBURGH_CITY"});
    s.visit_center("OREBURGH_CITY_POKECENTER_1F");

    s.checkpoint("01.03b", "Oreburgh Mine training (Chimchar)");
    s.note("train in Oreburgh Mine, for a team that is weak against rock");

    s.checkpoint("01.04", "Oreburgh Gym");
    s.go("OREBURGH_CITY_GYM");
    s.talk(3);
    s.talk(0);
    s.expect_badge(0);
    s.expect_item("TM76");
    s.expect_beaten(246);

    s.checkpoint("01.05", "Oreburgh to Route 203");
    s.go({"OREBURGH_CITY", "OREBURGH_GATE_1F", "ROUTE_203"});
    s.walk_local(55, 9);

    s.checkpoint("01.06", "Route 203 to Jubilife");
    s.go("JUBILIFE_CITY");
    s.walk_local(47, 8);

    s.checkpoint("01.07", "Jubilife: Rowan, Dawn and the Galactic grunts");
    s.trigger(4);
    s.expect_beaten(414);
    s.expect_beaten(415);

    s.checkpoint("01.08", "Jubilife to the Ravaged Path");
    s.go({"ROUTE_204_SOUTH", "RAVAGED_PATH"});

    s.checkpoint("01.09", "Ravaged Path");
    s.go("ROUTE_204_NORTH");

    s.checkpoint("01.10", "Route 204 to Floaroma");
    s.go("FLOAROMA_TOWN");
    s.walk_local(11, 29);

    s.checkpoint("01.11", "Floaroma's old couple");
    s.note("the old couple with Mew and Jirachi is only in Brilliant Diamond and Shining Pearl");
    s.walk_local(4, 26);
}


}
}
