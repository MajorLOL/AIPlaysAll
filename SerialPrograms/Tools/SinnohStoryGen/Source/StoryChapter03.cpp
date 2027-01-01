/*  Sinnoh Story Generator: chapter 03, Jupiter, Hearthome City and Maylene
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_chapter_03(Story& s){
    s.checkpoint("03.01", "Team Galactic's building in Eterna City: Commander Jupiter");
    s.go({
        "TEAM_GALACTIC_ETERNA_BUILDING_1F", "TEAM_GALACTIC_ETERNA_BUILDING_2F", "TEAM_GALACTIC_ETERNA_BUILDING_3F",
        "TEAM_GALACTIC_ETERNA_BUILDING_4F",
    });
    s.talk(0);
    s.go({
        "TEAM_GALACTIC_ETERNA_BUILDING_3F", "TEAM_GALACTIC_ETERNA_BUILDING_2F", "TEAM_GALACTIC_ETERNA_BUILDING_1F",
        "ETERNA_CITY",
    });
    s.visit_center("ETERNA_CITY_POKECENTER_1F");
    s.expect_beaten(406);

    s.checkpoint("03.02", "The Explorer Kit, the Bicycle and the Cycling Road");
    s.go("ETERNA_CITY_UNDERGROUND_MAN_HOUSE");
    s.talk(2);
    s.go({"ETERNA_CITY", "CYCLE_SHOP"});
    s.talk(0);
    s.expect_item("BICYCLE");
    s.go({"ETERNA_CITY", "ROUTE_206_CYCLING_ROAD_NORTH_GATE", "ROUTE_206", "ROUTE_206_CYCLING_ROAD_SOUTH_GATE"});
    s.warp(1);
    s.go("ROUTE_207");
    s.trigger(2);                                       //  Dawn's choice of a hand

    s.checkpoint("03.03", "Mt. Coronet to Hearthome City: Barry");
    s.go("MT_CORONET_1F_SOUTH");
    s.trigger(2);                                       //  Cyrus
    s.go({"ROUTE_208", "ROUTE_208_GATE_TO_HEARTHOME_CITY", "HEARTHOME_CITY"});
    s.trigger(23);                                      //  Keira's Buneary
    s.visit_center("HEARTHOME_CITY_POKECENTER_1F");
    s.talk(35);
    s.go({"CONTEST_HALL_LOBBY", "HEARTHOME_CITY"});
    s.trigger(2);                                       //  Barry in front of the gate to Route 209
    s.visit_center("HEARTHOME_CITY_POKECENTER_1F");
    s.expect_rival_beaten(470);

    s.checkpoint("03.04", "Route 209 and the Lost Tower: Strength");
    s.go({"ROUTE_209_GATE_TO_HEARTHOME_CITY", "ROUTE_209"});
    s.go({
        "ROUTE_209_LOST_TOWER_1F", "ROUTE_209_LOST_TOWER_2F", "ROUTE_209_LOST_TOWER_3F", "ROUTE_209_LOST_TOWER_4F",
        "ROUTE_209_LOST_TOWER_5F",
    });
    s.talk(0);
    s.talk(1);
    s.expect_item("HM04");
    s.go({
        "ROUTE_209_LOST_TOWER_4F", "ROUTE_209_LOST_TOWER_3F", "ROUTE_209_LOST_TOWER_2F", "ROUTE_209_LOST_TOWER_1F",
        "ROUTE_209",
    });
    s.go("SOLACEON_TOWN");
    s.visit_center("SOLACEON_TOWN_POKECENTER_1F");

    s.checkpoint("03.05", "Route 210 and Route 215 to Veilstone City");
    s.go({"ROUTE_210_SOUTH", "ROUTE_215", "ROUTE_215_GATE_TO_VEILSTONE_CITY", "VEILSTONE_CITY"});
    s.visit_center("VEILSTONE_CITY_POKECENTER_1F");

    s.checkpoint("03.06", "Veilstone Gym: Maylene");
    s.trigger(16);                                      //  Dawn, on the way to the Gym
    s.go("VEILSTONE_CITY_GYM");
    s.talk(0);
    s.expect_badge(2);
    s.go("VEILSTONE_CITY");
    s.expect_beaten(317);
}


}
}
