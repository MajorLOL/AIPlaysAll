/*  Sinnoh Story Generator: Platinum, The Distortion World and Sunyshore City
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_platinum_09(Story& s){
    s.checkpoint("09.01", "The Distortion World: down to the boulders");
    s.trigger(4);
    s.go("DISTORTION_WORLD_B1F");
    s.trigger(3);                                       //  Mesprit, over the wall in the west
    s.go("DISTORTION_WORLD_B2F");
    s.talk(128);                                        //  Cynthia, on the wall
    s.go("DISTORTION_WORLD_B3F");
    s.answer(1);
    s.trigger(2);                                       //  Cyrus
    s.go("DISTORTION_WORLD_B5F");
    s.checkpoint("09.02", "The Distortion World: three boulders, three holes");
    s.boulder(130, 86, 57);
    s.boulder(128, 76, 68);
    s.go({"DISTORTION_WORLD_B4F", "DISTORTION_WORLD_B3F"});
    s.lift(95, 70);
    s.down_the_water();
    s.boulder(129, 97, 67);
    s.go("DISTORTION_WORLD_B6F");
    s.boulder(128, 68, 67);                             //  Mesprit's
    s.boulder(130, 85, 60);                             //  Uxie's
    s.boulder(129, 96, 68);                             //  Azelf's
    s.talk(134);                                        //  Cynthia
    s.go("DISTORTION_WORLD_B7F");
    s.trigger(4);
    s.mend();
    s.checkpoint("09.03", "The Distortion World: Cyrus");
    s.talk(129);                                        //  And Cynthia heals the party
    s.expect_beaten(404);
    s.walk(89, 58);
    s.press(Dir::North);
    s.trigger(7);
    s.walk(15, 17);
    s.trigger(8);
    s.checkpoint("09.04", "Giratina, and back to Sinnoh");
    s.talk(128);
    s.answer(0);
    s.talk(131);                                        //  The way out
    s.expect_map("SENDOFF_SPRING");
    s.checkpoint("09.05", "Back to Hearthome City, on the way to the professor");
    s.go({"SPRING_PATH", "ROUTE_214"});
    s.item(17);                                         //  A Rare Candy
    s.go({"ROUTE_214_GATE_TO_VEILSTONE_CITY", "VEILSTONE_CITY"});
    s.visit_center("VEILSTONE_CITY_POKECENTER_1F");
    s.go({"VEILSTONE_STORE_1F", "VEILSTONE_STORE_2F"});
    s.shop(4, {{"X_ATTACK", 8}, {"X_SPECIAL", 8}, {"X_SPEED", 8}, {"X_SP_DEF", 8}});
    s.go({"VEILSTONE_STORE_1F", "VEILSTONE_CITY"});
    s.go({"ROUTE_215_GATE_TO_VEILSTONE_CITY", "ROUTE_215", "ROUTE_210_SOUTH", "SOLACEON_TOWN"});
    s.visit_center("SOLACEON_TOWN_POKECENTER_1F");
    s.go({"ROUTE_209", "ROUTE_209_GATE_TO_HEARTHOME_CITY", "HEARTHOME_CITY"});
    s.visit_center("HEARTHOME_CITY_POKECENTER_1F");
    s.checkpoint("09.06", "Sandgem Town: what Professor Rowan says");
    s.go({"ROUTE_208_GATE_TO_HEARTHOME_CITY", "ROUTE_208", "MT_CORONET_1F_SOUTH", "ROUTE_207", "OREBURGH_CITY"});
    s.visit_center("OREBURGH_CITY_POKECENTER_1F");
    s.go({"OREBURGH_GATE_1F", "ROUTE_203", "JUBILIFE_CITY", "ROUTE_202", "SANDGEM_TOWN"});
    s.go("SANDGEM_TOWN_POKEMON_RESEARCH_LAB");          //  A scene opens the road to Sunyshore City
    s.expect_var(0x4112, 1);
    s.go("SANDGEM_TOWN");
    s.visit_center("SANDGEM_TOWN_POKECENTER_1F");
    s.checkpoint("09.07", "Back to Hearthome City once more");
    s.go({"ROUTE_202", "JUBILIFE_CITY", "ROUTE_203", "OREBURGH_GATE_1F", "OREBURGH_CITY"});
    s.visit_center("OREBURGH_CITY_POKECENTER_1F");
    s.go("ROUTE_207");
    s.bicycle(true);                                    //  Up the mud
    s.go("MT_CORONET_1F_SOUTH");
    s.bicycle(false);
    s.go({"ROUTE_208", "ROUTE_208_GATE_TO_HEARTHOME_CITY", "HEARTHOME_CITY"});
    s.visit_center("HEARTHOME_CITY_POKECENTER_1F");
    s.checkpoint("09.08", "To Sunyshore City");
    s.go({"ROUTE_212_GATE_TO_HEARTHOME_CITY", "ROUTE_212_NORTH", "ROUTE_212_SOUTH", "PASTORIA_CITY"});
    s.visit_center("PASTORIA_CITY_POKECENTER_1F");
    s.go({"ROUTE_213_GATE_TO_PASTORIA_CITY", "ROUTE_213", "GRAND_LAKE_ROUTE_213_LOBBY"});
    s.warp(0);
    s.go("VALOR_LAKEFRONT");
    s.checkpoint("09.09", "The anglers of Route 222");
    s.go("ROUTE_222");
    s.beat({6, 1, 2, 4, 0});
    s.mend();
    s.checkpoint("09.10", "Over the beach to Sunyshore City");
    s.beat({3, 9});
    s.item(19);                                         //  A Full Restore
    s.beat({10, 5, 7});
    s.go({"ROUTE_222_GATE_TO_SUNYSHORE_CITY", "SUNYSHORE_CITY"});
    s.visit_center("SUNYSHORE_CITY_POKECENTER_1F");
}


}
}
