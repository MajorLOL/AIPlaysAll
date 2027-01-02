/*  Sinnoh Story Generator: Platinum, Byron and Iron Island
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_platinum_06(Story& s){
    s.checkpoint("06.01", "Back to Hearthome City");
    s.talk(4);                                          //  Cynthia sends us to the library of Canalave City
    s.go({"ROUTE_210_NORTH", "ROUTE_210_SOUTH", "SOLACEON_TOWN"});
    s.visit_center("SOLACEON_TOWN_POKECENTER_1F");
    s.go({"ROUTE_209", "ROUTE_209_GATE_TO_HEARTHOME_CITY", "HEARTHOME_CITY"});
    s.visit_center("HEARTHOME_CITY_POKECENTER_1F");
    s.checkpoint("06.02", "Through Mt. Coronet to Jubilife City");
    s.go({"ROUTE_208_GATE_TO_HEARTHOME_CITY", "ROUTE_208", "MT_CORONET_1F_SOUTH", "ROUTE_207", "OREBURGH_CITY"});
    s.visit_center("OREBURGH_CITY_POKECENTER_1F");
    s.go({"OREBURGH_GATE_1F", "ROUTE_203", "JUBILIFE_CITY"});
    s.visit_center("JUBILIFE_CITY_POKECENTER_1F");
    s.checkpoint("06.03", "Over the water of Route 218 to Canalave City");
    s.go({"ROUTE_218_GATE_TO_JUBILIFE_CITY", "ROUTE_218"});
    s.beat({2, 3, 0, 1});
    s.item(6);                                          //  A Rare Candy
    s.item(7);
    s.go("ROUTE_218_GATE_TO_CANALAVE_CITY");
    s.trigger(2);                                       //  The assistant of the Professor
    s.go("CANALAVE_CITY");
    s.visit_center("CANALAVE_CITY_POKECENTER_1F");
    s.checkpoint("06.04", "Training for the rival and Byron");
    s.visit_mart("CANALAVE_CITY_MART", {{"HYPER_POTION", 12}, {"REVIVE", 3}});
    s.go({"ROUTE_218_GATE_TO_CANALAVE_CITY", "ROUTE_218"});
    s.train("Byron", {"ROUTE_218_GATE_TO_CANALAVE_CITY", "CANALAVE_CITY", "CANALAVE_CITY_POKECENTER_1F"});
    s.go({"ROUTE_218_GATE_TO_CANALAVE_CITY", "CANALAVE_CITY"});
    s.visit_center("CANALAVE_CITY_POKECENTER_1F");
    s.checkpoint("06.05", "The rival on the bridge of Canalave City");
    s.trigger(2);
    s.expect_rival_beaten(476);
    s.visit_center("CANALAVE_CITY_POKECENTER_1F");
    s.checkpoint("06.06", "Canalave Gym");
    s.go("CANALAVE_CITY_GYM");
    s.stand_by(4);
    s.mend();
    s.checkpoint("06.07", "The Mine Badge: Byron");
    s.talk(4);
    s.expect_badge(5);
    s.go("CANALAVE_CITY");
    s.teach_fighter("TM91", {"PIPLUP"});                //  Flash Cannon, from Byron
    s.visit_center("CANALAVE_CITY_POKECENTER_1F");
    s.checkpoint("06.08", "HM04 on Iron Island, and the library");
    s.talk(16);                                         //  The sailor
    s.expect_map("IRON_ISLAND");
    s.talk(1);                                          //  Riley
    s.expect_item("HM04");
    s.talk(0);
    s.expect_map("CANALAVE_CITY");
    s.teach("HM04", "BIBAREL");
    s.visit_center("CANALAVE_CITY_POKECENTER_1F");
    s.talk(18);                                         //  The rival goes in
    s.go({"CANALAVE_LIBRARY_1F", "CANALAVE_LIBRARY_2F", "CANALAVE_LIBRARY_3F"});
    s.go({"CANALAVE_LIBRARY_2F", "CANALAVE_LIBRARY_1F", "CANALAVE_CITY"});
    s.visit_center("CANALAVE_CITY_POKECENTER_1F");
}


}
}
