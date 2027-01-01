/*  Sinnoh Story Generator: chapter 05, Fantina
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_chapter_05(Story& s){
    s.checkpoint("05.01", "Hearthome Gym: Fantina");
    s.fly("HEARTHOME_CITY");
    s.visit_center("HEARTHOME_CITY_POKECENTER_1F");
    s.go({
        "HEARTHOME_CITY_GYM_ENTRANCE_ROOM", "HEARTHOME_CITY_GYM_LEADER_ROOM", "HEARTHOME_CITY_DP_GYM_ELEVATOR_ROOM_1",
        "HEARTHOME_CITY_DP_GYM_ELEVATOR_ROOM_2", "HEARTHOME_CITY_DP_GYM_LEADER_ROOM",
    });
    s.talk(0);
    s.expect_badge(4);
    s.go({
        "HEARTHOME_CITY_DP_GYM_ELEVATOR_ROOM_2", "HEARTHOME_CITY_DP_GYM_ELEVATOR_ROOM_1", "HEARTHOME_CITY_GYM_LEADER_ROOM",
        "HEARTHOME_CITY_GYM_ENTRANCE_ROOM", "HEARTHOME_CITY",
    });
    s.visit_center("HEARTHOME_CITY_POKECENTER_1F");
    s.expect_beaten(318);
}


}
}
