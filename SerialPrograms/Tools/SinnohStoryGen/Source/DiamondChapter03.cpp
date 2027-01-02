/*  Sinnoh Story Generator: Diamond and Pearl, Jupiter, the Bicycle, and Hearthome City
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_diamond_03(Story& s){
    s.checkpoint("03.01", "Team Galactic's building in Eterna City");
    s.go("TEAM_GALACTIC_ETERNA_BUILDING_1F");
    s.beat({2, 3});
    s.go("TEAM_GALACTIC_ETERNA_BUILDING_2F");
    s.beat({2, 3});
    s.go("TEAM_GALACTIC_ETERNA_BUILDING_3F");
    s.beat({1, 2});
    s.go("TEAM_GALACTIC_ETERNA_BUILDING_4F");
    s.stand_by(0);
    s.mend();
    s.checkpoint("03.02", "Commander Jupiter in Eterna City");
    s.talk(0);
    s.expect_beaten(406);
    s.go({
        "TEAM_GALACTIC_ETERNA_BUILDING_3F", "TEAM_GALACTIC_ETERNA_BUILDING_2F", "TEAM_GALACTIC_ETERNA_BUILDING_1F",
        "ETERNA_CITY",
    });
    s.visit_center("ETERNA_CITY_POKECENTER_1F");
    s.checkpoint("03.03", "The Explorer Kit and the Bicycle");
    s.go("ETERNA_CITY_UNDERGROUND_MAN_HOUSE");
    s.talk(2);
    s.go({"ETERNA_CITY", "CYCLE_SHOP"});
    s.talk(0);
    s.expect_item("BICYCLE");
    s.go("ETERNA_CITY");
    s.visit_center("ETERNA_CITY_POKECENTER_1F");
    s.checkpoint("03.04", "The Cycling Road");
    s.go({"ROUTE_206_CYCLING_ROAD_NORTH_GATE", "ROUTE_206"});   //  The game puts us on the Bicycle, and takes us off
    s.beat({0, 1, 2, 3, 4, 5, 6, 7});
    s.go("ROUTE_206_CYCLING_ROAD_SOUTH_GATE");
    s.warp(1);
    s.go("ROUTE_207");
    s.mend();
    s.checkpoint("03.05", "Route 207, and our counterpart");
    s.trigger(2);                                       //  Our counterpart, with the Vs. Seeker
    s.beat({1, 3, 2, 5, 4});
    s.mend();
    s.checkpoint("03.06", "Through Mt. Coronet to Hearthome City");
    s.go("MT_CORONET_1F_SOUTH");
    s.trigger(2);                                       //  Cyrus
    s.go("ROUTE_208");
    s.beat({0, 2, 3, 5, 6});
    s.go({"ROUTE_208_GATE_TO_HEARTHOME_CITY", "HEARTHOME_CITY"});
    s.trigger(23);                                      //  Keira and her Buneary
    s.visit_center("HEARTHOME_CITY_POKECENTER_1F");
    s.checkpoint("03.07", "The rival in Hearthome City");
    s.visit_mart("HEARTHOME_CITY_MART", {{"POKE_BALL", 10}, {"SUPER_POTION", 10}});
    s.talk(35);                                         //  Fantina, on her way to the contest
    s.go({"CONTEST_HALL_LOBBY", "HEARTHOME_CITY"});
    s.trigger(2);
    s.expect_rival_beaten(470);
    s.visit_center("HEARTHOME_CITY_POKECENTER_1F");
}


}
}
