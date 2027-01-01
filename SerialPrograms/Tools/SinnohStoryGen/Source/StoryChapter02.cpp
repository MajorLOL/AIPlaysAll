/*  Sinnoh Story Generator: chapter 02, Mars and Gardenia
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_chapter_02(Story& s){
    s.checkpoint("02.01", "Floaroma Meadow: two Grunts and the Works Key");
    s.visit_center("FLOAROMA_TOWN_POKECENTER_1F");
    s.go("ROUTE_205_SOUTH");
    s.trigger(6);                                       //  The girl whose father does not come home
    s.go({"FLOAROMA_TOWN", "FLOAROMA_MEADOW"});
    s.trigger(2);
    s.expect_item("WORKS_KEY");
    s.go("FLOAROMA_TOWN");
    s.visit_center("FLOAROMA_TOWN_POKECENTER_1F");
    s.expect_beaten(296);
    s.expect_beaten(297);

    s.checkpoint("02.02", "Valley Windworks: Commander Mars");
    s.go({"ROUTE_205_SOUTH", "VALLEY_WINDWORKS_OUTSIDE"});
    s.talk(0);
    s.check(243, 654);
    s.go("VALLEY_WINDWORKS_BUILDING");
    s.trigger(4);
    s.go({"VALLEY_WINDWORKS_OUTSIDE", "ROUTE_205_SOUTH", "FLOAROMA_TOWN"});
    s.visit_center("FLOAROMA_TOWN_POKECENTER_1F");
    s.expect_beaten(843);
    s.expect_beaten(295);

    s.checkpoint("02.03", "Eterna Forest with Cheryl, to Eterna City");
    s.go({"ROUTE_205_SOUTH", "ETERNA_FOREST"});
    s.trigger(1);
    s.warp(3);
    s.go("ETERNA_CITY");
    s.visit_center("ETERNA_CITY_POKECENTER_1F");

    s.checkpoint("02.04", "Eterna Gym: Gardenia");
    s.go("ETERNA_CITY_GYM");
    s.talk(1);
    s.go("ETERNA_CITY_DP_GYM");
    s.talk(4);
    s.talk(1);
    s.talk(2);
    s.talk(3);
    s.talk(0);
    s.expect_badge(1);
    s.go({"ETERNA_CITY_GYM", "ETERNA_CITY"});
    if (!s.has_item("HM01")){                            //  Or on the way to the grass of Route 211
        s.trigger(1);                                   //  Cynthia gives Cut
    }
    s.expect_item("HM01");
    s.visit_center("ETERNA_CITY_POKECENTER_1F");
    s.expect_beaten(315);
}


}
}
