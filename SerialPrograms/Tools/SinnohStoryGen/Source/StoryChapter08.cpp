/*  Sinnoh Story Generator: chapter 08, Galactic HQ, Spear Pillar and Volkner
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_chapter_08(Story& s){
    s.checkpoint("08.01", "The Storage Key and the Galactic Key");
    s.fly("VEILSTONE_CITY");
    s.visit_center("VEILSTONE_CITY_POKECENTER_1F");
    s.talk(24);                                         //  The Grunt who drops the Storage Key
    s.item(23);
    s.expect_item("STORAGE_KEY");
    s.go("VEILSTONE_CITY_GALACTIC_WAREHOUSE");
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

    s.checkpoint("08.02", "Galactic HQ: Cyrus and Commander Saturn");
    s.warp(15);
    s.talk(5);                                          //  The locked door
    s.go("GALACTIC_HQ_2F");
    s.warp(10);
    s.check(44, 5);                                     //  A bed: heals
    s.go("GALACTIC_HQ_3F");
    s.warp(4);
    s.go("GALACTIC_HQ_4F");
    s.talk(1);                                          //  Cyrus's door
    s.trigger(1);
    s.expect_item("MASTER_BALL");
    s.go({"GALACTIC_HQ_LABORATORY", "GALACTIC_HQ_CONTROL_ROOM"});
    s.talk(0);
    s.check(8, 5);                                      //  The button that frees the three Pokemon
    s.go({"GALACTIC_HQ_LABORATORY", "GALACTIC_HQ_4F", "GALACTIC_HQ_1F", "VEILSTONE_CITY"});
    s.visit_center("VEILSTONE_CITY_POKECENTER_1F");
    s.expect_beaten(403);
    s.expect_beaten(409);

    s.checkpoint("08.03", "Up Mt. Coronet");
    s.fly("HEARTHOME_CITY");
    s.go({"ROUTE_208_GATE_TO_HEARTHOME_CITY", "ROUTE_208", "MT_CORONET_1F_SOUTH", "MT_CORONET_2F"});
    s.warp(2);
    s.go({"MT_CORONET_3F", "MT_CORONET_OUTSIDE_SOUTH"});
    s.warp(1);
    s.go({"MT_CORONET_OUTSIDE_NORTH", "MT_CORONET_4F_ROOM_3", "MT_CORONET_5F", "MT_CORONET_6F"});

    s.checkpoint("08.04", "Spear Pillar: Mars, Jupiter, Cyrus and Dialga or Palkia");
    s.go("SPEAR_PILLAR");
    s.trigger(3);                                       //  Two Grunts
    s.trigger(4);                                       //  The portal opens
    s.trigger(5);                                       //  Mars and Jupiter, with Barry
    s.trigger(10);                                      //  Cyrus is beaten: the Pokemon
    s.go({"MT_CORONET_6F", "MT_CORONET_5F", "MT_CORONET_4F_ROOM_3", "MT_CORONET_OUTSIDE_NORTH"});
    s.expect_beaten(521);
    s.expect_beaten(527);
    s.expect_beaten(528);
    s.expect_beaten(407);
    s.expect_beaten(404);

    s.checkpoint("08.05", "Route 222 to Sunyshore City");
    s.fly("PASTORIA_CITY");
    s.visit_center("PASTORIA_CITY_POKECENTER_1F");
    s.go({"ROUTE_213_GATE_TO_PASTORIA_CITY", "ROUTE_213", "GRAND_LAKE_ROUTE_213_LOBBY"});
    s.warp(0);
    s.go({"VALOR_LAKEFRONT", "ROUTE_222", "ROUTE_222_GATE_TO_SUNYSHORE_CITY", "SUNYSHORE_CITY"});
    s.visit_center("SUNYSHORE_CITY_POKECENTER_1F");

    s.checkpoint("08.06", "Sunyshore Gym: Volkner");
    s.warp(10);                                         //  The lift of the lighthouse
    s.talk(2);
    s.warp(0);
    s.talk(18);                                         //  Flint, in front of the Gym
    s.go({"SUNYSHORE_CITY_GYM_ROOM_1", "SUNYSHORE_CITY_GYM_ROOM_2", "SUNYSHORE_CITY_GYM_ROOM_3"});
    s.talk(0);
    s.expect_badge(7);
    s.go({"SUNYSHORE_CITY_GYM_ROOM_2", "SUNYSHORE_CITY_GYM_ROOM_1", "SUNYSHORE_CITY"});
    s.trigger(8);                                       //  Jasmine on the beach
    s.expect_item("HM07");
    s.visit_center("SUNYSHORE_CITY_POKECENTER_1F");
    s.expect_beaten(320);
}


}
}
