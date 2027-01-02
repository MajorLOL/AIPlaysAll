/*  Sinnoh Story Generator: Platinum, Roark, to Floaroma Town
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_platinum_01(Story& s){
    s.checkpoint("01.01", "Training on Route 202");
    s.go("ROUTE_202");
    s.train("Route 203", {"JUBILIFE_CITY", "JUBILIFE_CITY_POKECENTER_1F"});
    s.go("JUBILIFE_CITY");
    s.visit_center("JUBILIFE_CITY_POKECENTER_1F");
    s.checkpoint("01.02", "The rival on Route 203");
    s.go("ROUTE_203");
    s.trigger(6);
    s.expect_rival_beaten(247);
    s.go("JUBILIFE_CITY");
    s.visit_center("JUBILIFE_CITY_POKECENTER_1F");
    s.checkpoint("01.03", "Route 203 to Oreburgh City");
    s.go("ROUTE_203");
    s.beat({0, 1, 2, 3, 4});
    s.go("OREBURGH_GATE_1F");
    s.beat({0, 1});
    s.go("OREBURGH_CITY");
    s.expect_item("HM06");
    s.trigger(3);                                       //  A boy walks us to the Gym
    s.visit_center("OREBURGH_CITY_POKECENTER_1F");
    s.teach("HM06", "BIDOOF");
    s.checkpoint("01.04", "Oreburgh Mine: the Gym Leader is at work");
    s.go({"OREBURGH_MINE_B1F", "OREBURGH_MINE_B2F"});
    s.beat({6, 5});
    s.item(4);
    s.talk(0);
    s.go({"OREBURGH_MINE_B1F", "OREBURGH_CITY"});
    s.visit_center("OREBURGH_CITY_POKECENTER_1F");
    s.checkpoint("01.05", "Oreburgh Gym: the trainers");
    s.go("OREBURGH_CITY_GYM");
    s.beat({3, 2});
    s.go("OREBURGH_CITY");
    s.visit_center("OREBURGH_CITY_POKECENTER_1F");
    s.checkpoint("01.06", "Training in Oreburgh Mine");
    s.visit_mart("OREBURGH_CITY_MART", {{"POTION", 6}});
    s.go("OREBURGH_MINE_B1F");
    s.train("Roark", {"OREBURGH_CITY", "OREBURGH_CITY_POKECENTER_1F"});
    s.go("OREBURGH_CITY");
    s.visit_center("OREBURGH_CITY_POKECENTER_1F");
    s.checkpoint("01.07", "Oreburgh Gym: Roark");
    s.go("OREBURGH_CITY_GYM");
    s.talk(0);
    s.expect_badge(0);
    s.expect_beaten(246);
    s.go("OREBURGH_CITY");
    s.visit_center("OREBURGH_CITY_POKECENTER_1F");
    s.checkpoint("01.08", "Back to Jubilife City");
    s.go({"OREBURGH_GATE_1F", "ROUTE_203", "JUBILIFE_CITY"});
    s.visit_center("JUBILIFE_CITY_POKECENTER_1F");
    s.checkpoint("01.09", "Two Grunts in Jubilife City");
    s.trigger(4);
    s.expect_beaten(414);
    s.expect_beaten(415);
    s.go("ROUTE_204_SOUTH");
    s.go("JUBILIFE_CITY");
    s.visit_center("JUBILIFE_CITY_POKECENTER_1F");
    s.checkpoint("01.10", "Route 204 and the Ravaged Path to Floaroma Town");
    s.go("ROUTE_204_SOUTH");
    s.beat({0, 1});
    s.go("RAVAGED_PATH");
    s.item(30);
    s.go("ROUTE_204_NORTH");
    s.beat({1, 0, 2});
    s.go("FLOAROMA_TOWN");
    s.go("FLOAROMA_TOWN_MIDDLE_HOUSE");
    s.talk(1);
    s.expect_item("TM88");
    s.go("FLOAROMA_TOWN");
    s.teach_fighter("TM88", {"PIPLUP"});                //  Pluck, for Gardenia
    s.visit_center("FLOAROMA_TOWN_POKECENTER_1F");
}


}
}
