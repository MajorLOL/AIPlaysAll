/*  Sinnoh Story Generator: Platinum, Jupiter, Hearthome City and Fantina
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_platinum_03(Story& s){
    s.checkpoint("03.01", "Up through Team Galactic's building in Eterna City");
    s.go("TEAM_GALACTIC_ETERNA_BUILDING_1F");
    s.beat({2, 3});
    s.warp(2);
    s.beat(2);
    s.warp(3);
    s.beat(2);
    s.warp(3);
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
    s.checkpoint("03.03", "Cynthia's Egg, the Bicycle and the Explorer Kit");
    s.trigger(26);                                      //  She stands in front of the shop until we take it
    s.go("CYCLE_SHOP");
    s.talk(0);
    s.expect_item("BICYCLE");
    s.go({"ETERNA_CITY", "ETERNA_CITY_UNDERGROUND_MAN_HOUSE"});
    s.talk(2);
    s.go("ETERNA_CITY");
    s.visit_center("ETERNA_CITY_POKECENTER_1F");
    s.checkpoint("03.04", "The Cycling Road");
    s.go("ROUTE_206_CYCLING_ROAD_NORTH_GATE");
    s.bicycle(true);
    s.trigger(3);
    s.go("ROUTE_206");
    s.beat({0, 1, 2, 3, 4, 5, 6, 7});
    s.go("ROUTE_206_CYCLING_ROAD_SOUTH_GATE");
    s.warp(1);
    s.bicycle(false);
    s.go("ROUTE_207");
    s.mend();
    s.checkpoint("03.05", "Route 207, and our counterpart");
    s.beat({1, 3});
    s.trigger(2);                                       //  Our counterpart, with the Vs. Seeker
    s.beat({2, 5, 4});
    s.mend();
    s.checkpoint("03.06", "Through Mt. Coronet to Hearthome City");
    s.go("MT_CORONET_1F_SOUTH");
    s.trigger(1);                                       //  Cyrus
    s.go("ROUTE_208");
    s.beat({2, 0, 3, 5, 6});
    s.go({"ROUTE_208_GATE_TO_HEARTHOME_CITY", "HEARTHOME_CITY"});
    s.trigger(21);                                      //  Keira and her Buneary
    s.visit_center("HEARTHOME_CITY_POKECENTER_1F");
    s.checkpoint("03.07", "A second helper, and training for Fantina");
    s.visit_mart("HEARTHOME_CITY_MART", {{"POKE_BALL", 10}, {"SUPER_POTION", 10}});
    s.go({"ROUTE_208_GATE_TO_HEARTHOME_CITY", "ROUTE_208"});
    s.catch_wild("BIBAREL");
    s.train("Fantina", {"ROUTE_208_GATE_TO_HEARTHOME_CITY", "HEARTHOME_CITY", "HEARTHOME_CITY_POKECENTER_1F"});
    s.go({"ROUTE_208_GATE_TO_HEARTHOME_CITY", "HEARTHOME_CITY"});
    s.visit_center("HEARTHOME_CITY_POKECENTER_1F");
    s.checkpoint("03.08", "The Relic Badge: Fantina");
    s.go("CONTEST_HALL_LOBBY");
    s.talk(10);                                         //  Fantina goes back to her Gym
    s.go({"HEARTHOME_CITY", "HEARTHOME_CITY_GYM_ENTRANCE_ROOM", "HEARTHOME_CITY_GYM_TRAINER_ROOM_1"});
    s.right_door({{0, 1}, {1, 2}, {2, 3}});
    s.right_door({{3, 1}, {4, 2}, {5, 3}, {6, 4}, {7, 5}});
    s.talk(0);
    s.expect_badge(4);
    s.go({"HEARTHOME_CITY_GYM_ENTRANCE_ROOM", "HEARTHOME_CITY"});
    s.teach_fighter("TM65", {"CHIMCHAR"});              //  Shadow Claw, from Fantina
    s.visit_center("HEARTHOME_CITY_POKECENTER_1F");
    s.checkpoint("03.09", "The rival leaves Hearthome City with us");
    s.go("ROUTE_209_GATE_TO_HEARTHOME_CITY");
    s.trigger(2);
    s.expect_rival_beaten(470);
    s.go("HEARTHOME_CITY");
    s.visit_center("HEARTHOME_CITY_POKECENTER_1F");
}


}
}
