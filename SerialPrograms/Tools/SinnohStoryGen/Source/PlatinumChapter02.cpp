/*  Sinnoh Story Generator: Platinum, Mars and Gardenia
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_platinum_02(Story& s){
    s.checkpoint("02.01", "The Windworks are locked: Floaroma Meadow and the Works Key");
    s.go({"ROUTE_205_SOUTH", "VALLEY_WINDWORKS_OUTSIDE"});
    s.talk(0);                                          //  A Grunt, who locks himself in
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
    s.beat({2, 0, 21, 4, 5, 1, 20});
    s.mend();
    s.checkpoint("02.05", "Eterna Forest with Cheryl to Eterna City");
    s.go("ETERNA_FOREST");
    s.trigger(1);                                       //  Cheryl comes along, and heals after every battle
    s.warp(3);
    s.beat({0, 1, 2});
    s.go("ETERNA_CITY");
    s.visit_center("ETERNA_CITY_POKECENTER_1F");
    s.checkpoint("02.06", "Eterna City: Cyrus, Cynthia and Gardenia");
    s.trigger(25);                                      //  Cyrus at the statue
    s.trigger(1);                                       //  Cynthia gives Cut
    s.expect_item("HM01");
    s.teach("HM01", "BIDOOF");
    s.talk(31);                                         //  Gardenia goes to her Gym
    s.visit_center("ETERNA_CITY_POKECENTER_1F");
    s.checkpoint("02.07", "Training for Gardenia");
    s.visit_mart("ETERNA_CITY_MART", {{"SUPER_POTION", 10}});
    s.go("ROUTE_211_WEST");
    s.beat({1, 2, 0});
    s.train("Gardenia", {"ETERNA_CITY", "ETERNA_CITY_POKECENTER_1F"});
    s.go("ETERNA_CITY");
    s.visit_center("ETERNA_CITY_POKECENTER_1F");
    s.checkpoint("02.08", "Eterna Gym: the flower clock");
    s.go("ETERNA_CITY_GYM");
    s.talk(2);                                          //  Each trainer turns the hands of the clock
    s.talk(3);
    s.talk(4);
    s.stand_by(1);
    s.mend();
    s.checkpoint("02.09", "The Forest Badge: Gardenia");
    s.talk(1);
    s.expect_badge(1);
    s.expect_beaten(315);
    s.go("ETERNA_CITY");
    s.teach_fighter("TM86");                            //  Grass Knot, from Gardenia
    s.visit_center("ETERNA_CITY_POKECENTER_1F");
}


}
}
