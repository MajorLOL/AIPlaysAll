/*  Sinnoh Story Generator: Diamond and Pearl, Team Galactic's building, and up Mt. Coronet
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_diamond_08(Story& s){
    s.checkpoint("08.01", "Veilstone City: the Storage Key and the Galactic Key");
    s.talk(24);                                         //  A Grunt drops the Storage Key
    s.item(23);
    s.expect_item("STORAGE_KEY");
    s.go({"VEILSTONE_STORE_1F", "VEILSTONE_STORE_2F"});
    s.shop(4, {{"X_ATTACK", 5}, {"X_SPECIAL", 5}, {"X_SPEED", 5}, {"X_SP__DEF", 5}});
    s.go("VEILSTONE_STORE_1F");
    s.shop(4, {{"HYPER_POTION", 10}, {"REVIVE", 3}});
    s.go({"VEILSTONE_CITY", "VEILSTONE_CITY_GALACTIC_WAREHOUSE"});
    s.talk(3);                                          //  The locked door
    s.go({"GALACTIC_HQ_B2F", "GALACTIC_HQ_B1F", "GALACTIC_HQ_1F"});
    s.warp(10);
    s.warp(12);
    s.go("GALACTIC_HQ_2F");
    s.warp(5);
    s.go({"GALACTIC_HQ_1F", "GALACTIC_HQ_B2F"});
    s.item(5);
    s.expect_item("GALACTIC_KEY");
    s.talk(6);                                          //  The locked door, from behind
    s.go({"VEILSTONE_CITY_GALACTIC_WAREHOUSE", "VEILSTONE_CITY"});
    s.visit_center("VEILSTONE_CITY_POKECENTER_1F");
    s.checkpoint("08.02", "Up through Team Galactic's building");
    s.warp(15);
    s.talk(5);                                          //  The door with the Galactic Key
    s.go("GALACTIC_HQ_2F");
    s.beat(4);
    s.warp(10);
    s.check(44, 5);                                     //  A bed, to rest
    s.go("GALACTIC_HQ_3F");
    s.warp(5);
    s.item(8);                                          //  An Elixir, for the League
    s.warp(6);
    s.warp(4);
    s.go("GALACTIC_HQ_4F");
    s.talk(1);
    s.mend();
    s.checkpoint("08.03", "Team Galactic's building: Cyrus");
    s.trigger(1);
    s.expect_beaten(403);
    s.expect_item("MASTER_BALL");
    s.go({"GALACTIC_HQ_LABORATORY", "GALACTIC_HQ_CONTROL_ROOM"});
    s.mend();
    s.checkpoint("08.04", "Team Galactic's building: Commander Saturn");
    s.talk(0);
    s.expect_beaten(409);
    s.check(8, 5);                                      //  The three Pokemon of the lakes are free
    s.go({"GALACTIC_HQ_LABORATORY", "GALACTIC_HQ_4F", "GALACTIC_HQ_1F", "VEILSTONE_CITY"});
    s.visit_center("VEILSTONE_CITY_POKECENTER_1F");
    s.checkpoint("08.05", "Back to Hearthome City");
    s.go({"ROUTE_215_GATE_TO_VEILSTONE_CITY", "ROUTE_215", "ROUTE_210_SOUTH", "SOLACEON_TOWN"});
    s.visit_center("SOLACEON_TOWN_POKECENTER_1F");
    s.go({"ROUTE_209", "ROUTE_209_GATE_TO_HEARTHOME_CITY", "HEARTHOME_CITY"});
    s.visit_center("HEARTHOME_CITY_POKECENTER_1F");
    s.checkpoint("08.06", "Rock Slide in Mt. Coronet");
    s.visit_mart("HEARTHOME_CITY_MART", {{"HYPER_POTION", 10}, {"REVIVE", 5}, {"MAX_REPEL", 5}});
    s.go({"ROUTE_208_GATE_TO_HEARTHOME_CITY", "ROUTE_208"});
    s.beat(1);
    s.go("MT_CORONET_1F_SOUTH");
    s.warp(2);
    s.item(2);                                          //  Rock Slide
    s.teach_fighter("TM80", {"TURTWIG", "CHIMCHAR"});
    s.go("MT_CORONET_1F_SOUTH");
    s.warp(2);
    s.checkpoint("08.07", "Training in Mt. Coronet for Spear Pillar");
    s.train("Mars and Jupiter at Spear Pillar", {"MT_CORONET_1F_SOUTH", "ROUTE_208", "ROUTE_208_GATE_TO_HEARTHOME_CITY", "HEARTHOME_CITY", "HEARTHOME_CITY_POKECENTER_1F"});
    s.go({"MT_CORONET_1F_SOUTH", "ROUTE_208", "ROUTE_208_GATE_TO_HEARTHOME_CITY", "HEARTHOME_CITY"});
    s.visit_center("HEARTHOME_CITY_POKECENTER_1F");
    s.checkpoint("08.08", "Up Mt. Coronet");
    s.go({"ROUTE_208_GATE_TO_HEARTHOME_CITY", "ROUTE_208", "MT_CORONET_1F_SOUTH"});
    s.warp(2);
    s.warp(2);
    s.go("MT_CORONET_3F");
    s.beat({0, 1});
    s.go("MT_CORONET_OUTSIDE_SOUTH");
    s.warp(1);
    s.beat({6, 7});
    s.mend();
    s.checkpoint("08.09", "To the top of Mt. Coronet");
    s.go({"MT_CORONET_OUTSIDE_NORTH", "MT_CORONET_4F_ROOM_3", "MT_CORONET_5F"});
    s.beat({0, 1});
    s.go("MT_CORONET_6F");
    s.beat(0);
    s.mend();
    s.checkpoint("08.10", "Spear Pillar: two Grunts");
    s.go("SPEAR_PILLAR");
    s.trigger(3);                                       //  Two Grunts
    s.expect_beaten(521);
    s.expect_beaten(527);
    s.mend();
    s.checkpoint("08.11", "Spear Pillar: Commanders Mars and Jupiter, and Cyrus");
    s.trigger(4);                                       //  What Cyrus does there
    s.trigger(5);                                       //  With the rival: Mars and Jupiter. He heals us, then Cyrus
    s.expect_beaten(528);
    s.expect_beaten(407);
    s.expect_beaten(404);
    s.mend();
    s.checkpoint("08.12", "Spear Pillar: Dialga or Palkia");
    s.trigger(10);
    s.expect_var(0x4098, 4);
}


}
}
