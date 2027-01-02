/*  Sinnoh Story Generator: Diamond and Pearl, To the Forest Badge
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_diamond_02(Story& s){
    s.checkpoint("02.01", "Floaroma Meadow: two Grunts and the Works Key");
    s.go("ROUTE_205_SOUTH");
    s.trigger(6);                                       //  The girl whose father does not come home
    s.go("VALLEY_WINDWORKS_OUTSIDE");
    s.talk(0);                                          //  A Grunt, who locks himself in
    s.expect_beaten(843);
    s.go({"ROUTE_205_SOUTH", "FLOAROMA_TOWN"});
    s.visit_center("FLOAROMA_TOWN_POKECENTER_1F");
    s.go("FLOAROMA_MEADOW");
    s.trigger(2);                                       //  Two Grunts, one after the other
    s.expect_item("WORKS_KEY");
    s.expect_beaten(296);
    s.expect_beaten(297);
    s.go("FLOAROMA_TOWN");
    s.visit_center("FLOAROMA_TOWN_POKECENTER_1F");
    s.checkpoint("02.02", "Shopping and training for Mars");
    s.visit_mart("FLOAROMA_TOWN_MART", {{"SUPER_POTION", 8}});
    s.go({"ROUTE_205_SOUTH", "VALLEY_WINDWORKS_OUTSIDE"});
    s.train("Mars", {"ROUTE_205_SOUTH", "FLOAROMA_TOWN", "FLOAROMA_TOWN_POKECENTER_1F"});
    s.go({"ROUTE_205_SOUTH", "FLOAROMA_TOWN"});
    s.visit_center("FLOAROMA_TOWN_POKECENTER_1F");
    s.checkpoint("02.03", "Valley Windworks: Commander Mars");
    s.go({"ROUTE_205_SOUTH", "VALLEY_WINDWORKS_OUTSIDE"});
    s.check(243, 654);                                  //  The key
    s.go("VALLEY_WINDWORKS_BUILDING");
    s.beat({3, 4});
    s.trigger(4);
    s.expect_beaten(295);
    s.go({"VALLEY_WINDWORKS_OUTSIDE", "ROUTE_205_SOUTH", "FLOAROMA_TOWN"});
    s.visit_center("FLOAROMA_TOWN_POKECENTER_1F");
    s.checkpoint("02.04", "The trainers of Route 205");
    s.go("ROUTE_205_SOUTH");
    s.beat({2, 0, 21, 3, 1, 4, 5, 20});
    s.mend();
    s.checkpoint("02.05", "Eterna Forest with Cheryl to Eterna City");
    s.go("ETERNA_FOREST");
    s.trigger(1);                                       //  Cheryl comes along, and heals after every battle
    s.warp(3);
    s.beat({0, 1, 2});
    s.go("ETERNA_CITY");
    s.visit_center("ETERNA_CITY_POKECENTER_1F");
    s.checkpoint("02.06", "Cynthia gives Cut, and training for Gardenia");
    s.trigger(1);
    s.expect_item("HM01");
    s.teach("HM01", "BIDOOF");
    s.visit_mart("ETERNA_CITY_MART", {{"SUPER_POTION", 10}});
    s.go("ROUTE_211_WEST");
    s.beat({1, 2, 0});
    s.train("Gardenia", {"ETERNA_CITY", "ETERNA_CITY_POKECENTER_1F"});
    s.go("ETERNA_CITY");
    s.visit_center("ETERNA_CITY_POKECENTER_1F");
    s.checkpoint("02.07", "Eterna Gym: the trainers in the flowers");
    s.go("ETERNA_CITY_GYM");
    s.talk(1);
    s.go("ETERNA_CITY_DP_GYM");
    s.talk(4);
    s.talk(1);
    s.talk(2);
    s.talk(3);
    s.stand_by(0);
    s.mend();
    s.checkpoint("02.08", "The Forest Badge: Gardenia");
    s.talk(0);
    s.expect_badge(1);
    s.expect_beaten(315);
    s.go({"ETERNA_CITY_GYM", "ETERNA_CITY"});
    s.teach_fighter("TM86");                            //  Grass Knot, from Gardenia
    s.visit_center("ETERNA_CITY_POKECENTER_1F");
}


}
}
