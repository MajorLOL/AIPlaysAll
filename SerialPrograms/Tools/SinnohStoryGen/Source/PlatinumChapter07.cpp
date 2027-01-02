/*  Sinnoh Story Generator: Platinum, The three lakes and Candice
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_platinum_07(Story& s){
    s.checkpoint("07.01", "Back to Eterna City");
    s.go({"ROUTE_218_GATE_TO_CANALAVE_CITY", "ROUTE_218", "ROUTE_218_GATE_TO_JUBILIFE_CITY", "JUBILIFE_CITY"});
    s.visit_center("JUBILIFE_CITY_POKECENTER_1F");
    s.go({"ROUTE_204_SOUTH", "RAVAGED_PATH", "ROUTE_204_NORTH", "FLOAROMA_TOWN", "ROUTE_205_SOUTH", "ROUTE_205_NORTH", "ETERNA_CITY"});
    s.visit_center("ETERNA_CITY_POKECENTER_1F");
    s.checkpoint("07.02", "Down the Cycling Road and through Mt. Coronet to Hearthome City");
    s.go("ROUTE_206_CYCLING_ROAD_NORTH_GATE");
    s.bicycle(true);
    s.go({"ROUTE_206", "ROUTE_206_CYCLING_ROAD_SOUTH_GATE"});
    s.warp(1);
    s.bicycle(false);
    s.go({"ROUTE_207", "MT_CORONET_1F_SOUTH", "ROUTE_208", "ROUTE_208_GATE_TO_HEARTHOME_CITY", "HEARTHOME_CITY"});
    s.visit_center("HEARTHOME_CITY_POKECENTER_1F");
    s.checkpoint("07.03", "Down Route 212");
    s.go({"ROUTE_212_GATE_TO_HEARTHOME_CITY", "ROUTE_212_NORTH"});
    s.beat({2, 3});
    s.item(18);                                         //  An Elixir
    s.go("ROUTE_212_SOUTH");
    s.beat({5, 8});
    s.mend();
    s.checkpoint("07.04", "Through the rain of Route 212 to Pastoria City");
    s.beat({1, 0, 32, 3});
    s.go("PASTORIA_CITY");
    s.visit_center("PASTORIA_CITY_POKECENTER_1F");
    s.checkpoint("07.05", "Training for Commander Saturn");
    s.visit_mart("PASTORIA_CITY_MART", {{"HYPER_POTION", 10}, {"FULL_HEAL", 4}, {"REVIVE", 3}});
    s.go({"ROUTE_213_GATE_TO_PASTORIA_CITY", "ROUTE_213"});
    s.train("Saturn at Lake Valor", {"ROUTE_213_GATE_TO_PASTORIA_CITY", "PASTORIA_CITY", "PASTORIA_CITY_POKECENTER_1F"});
    s.go({"ROUTE_213_GATE_TO_PASTORIA_CITY", "PASTORIA_CITY"});
    s.visit_center("PASTORIA_CITY_POKECENTER_1F");
    s.checkpoint("07.06", "To Lake Valor and its cavern");
    s.go({"ROUTE_213_GATE_TO_PASTORIA_CITY", "ROUTE_213", "GRAND_LAKE_ROUTE_213_LOBBY"});
    s.warp(0);
    s.go({"VALOR_LAKEFRONT", "LAKE_VALOR_DRAINED"});
    s.beat({5, 4, 6});
    s.go("VALOR_CAVERN");
    s.stand_by(1);
    s.mend();
    s.checkpoint("07.07", "Lake Valor: Commander Saturn");
    s.talk(1);
    s.expect_beaten(408);
    s.go({"LAKE_VALOR_DRAINED", "VALOR_LAKEFRONT", "ROUTE_213", "GRAND_LAKE_ROUTE_213_LOBBY"});
    s.warp(1);
    s.go({"ROUTE_213_GATE_TO_PASTORIA_CITY", "PASTORIA_CITY"});
    s.visit_center("PASTORIA_CITY_POKECENTER_1F");
    s.checkpoint("07.08", "Back to Hearthome City");
    s.go({"ROUTE_212_SOUTH", "ROUTE_212_NORTH", "ROUTE_212_GATE_TO_HEARTHOME_CITY", "HEARTHOME_CITY"});
    s.visit_center("HEARTHOME_CITY_POKECENTER_1F");
    s.checkpoint("07.09", "Through Mt. Coronet to Sandgem Town");
    s.go({"ROUTE_208_GATE_TO_HEARTHOME_CITY", "ROUTE_208", "MT_CORONET_1F_SOUTH", "ROUTE_207", "OREBURGH_CITY"});
    s.visit_center("OREBURGH_CITY_POKECENTER_1F");
    s.go({"OREBURGH_GATE_1F", "ROUTE_203", "JUBILIFE_CITY", "ROUTE_202", "SANDGEM_TOWN"});
    s.visit_center("SANDGEM_TOWN_POKECENTER_1F");
    s.checkpoint("07.10", "To Lake Verity");
    s.go({"ROUTE_201", "VERITY_LAKEFRONT", "LAKE_VERITY"});
    s.beat({2, 1, 3});
    s.stand_by(7);
    s.mend();
    s.checkpoint("07.11", "Lake Verity: Commander Mars");
    s.talk(7);
    s.expect_beaten(405);
    s.go({"VERITY_LAKEFRONT", "ROUTE_201", "SANDGEM_TOWN"});
    s.visit_center("SANDGEM_TOWN_POKECENTER_1F");
    s.checkpoint("07.12", "Back to Eterna City again");
    s.go({"ROUTE_202", "JUBILIFE_CITY", "ROUTE_204_SOUTH", "RAVAGED_PATH", "ROUTE_204_NORTH", "FLOAROMA_TOWN"});
    s.visit_center("FLOAROMA_TOWN_POKECENTER_1F");
    s.go({"ROUTE_205_SOUTH", "ROUTE_205_NORTH", "ETERNA_CITY"});
    s.visit_center("ETERNA_CITY_POKECENTER_1F");
    s.checkpoint("07.13", "Through Mt. Coronet to Route 216");
    s.go({"ROUTE_211_WEST", "MT_CORONET_1F_NORTH_ROOM_1"});
    s.warp(1);
    s.item(22);                                         //  A Full Restore
    s.item(21);                                         //  A Max Elixir
    s.warp(1);
    s.go("ROUTE_216");
    s.beat({1, 7, 4});
    s.go("ROUTE_216_HOUSE");
    s.talk(0);                                          //  A bed, to rest
    s.go("ROUTE_216");
    s.checkpoint("07.14", "Into the snow of Route 217");
    s.go("ROUTE_217");
    s.beat({7, 4, 0, 5});
    s.item(18);                                         //  A Rare Candy
    s.mend();
    s.checkpoint("07.15", "On through the snow to Snowpoint City");
    s.beat({2, 1, 6, 8});
    s.go({"ACUITY_LAKEFRONT", "SNOWPOINT_CITY"});
    s.visit_center("SNOWPOINT_CITY_POKECENTER_1F");
    s.checkpoint("07.16", "Snowpoint Gym: the trainers on the ice");
    s.visit_mart("SNOWPOINT_CITY_MART", {{"HYPER_POTION", 12}, {"REVIVE", 5}, {"FULL_HEAL", 4}});
    s.go("SNOWPOINT_CITY_GYM");
    s.beat({5, 3, 6, 7, 4, 2});
    s.go("SNOWPOINT_CITY");
    s.visit_center("SNOWPOINT_CITY_POKECENTER_1F");
    s.checkpoint("07.17", "Training for Candice");
    s.use_on_fighter("RARE_CANDY", 2);                  //  Of Routes 218 and 217
    s.go("ACUITY_LAKEFRONT");
    s.train("Candice", {"SNOWPOINT_CITY", "SNOWPOINT_CITY_POKECENTER_1F"});
    s.go("SNOWPOINT_CITY");
    s.visit_center("SNOWPOINT_CITY_POKECENTER_1F");
    s.checkpoint("07.18", "Snowpoint Gym: Candice");
    s.go("SNOWPOINT_CITY_GYM");
    s.talk(0);
    s.expect_badge(6);
    s.go("SNOWPOINT_CITY");
    s.visit_center("SNOWPOINT_CITY_POKECENTER_1F");
    s.checkpoint("07.19", "Lake Acuity");
    s.go({"ACUITY_LAKEFRONT", "ROUTE_217"});
    s.talk(10);
    s.teach("HM08", "BIBAREL");
    s.go({"ACUITY_LAKEFRONT", "LAKE_ACUITY"});
    s.warp(3);
    s.train("Cyrus and Saturn in Veilstone City", {"SNOWPOINT_CITY", "SNOWPOINT_CITY_POKECENTER_1F"});
    s.go("SNOWPOINT_CITY");
    s.visit_center("SNOWPOINT_CITY_POKECENTER_1F");
    s.checkpoint("07.20", "Back through Mt. Coronet to Celestic Town");
    s.go({"ACUITY_LAKEFRONT", "ROUTE_217", "ROUTE_216"});
    s.beat(0);
    s.item(11);                                         //  Ice Beam
    s.teach_fighter("TM13", {"PIPLUP"});
    s.go("MT_CORONET_1F_NORTH_ROOM_2");
    s.warp(0);
    s.warp(0);
    s.go("ROUTE_211_EAST");
    s.beat({1, 19, 2});
    s.go("CELESTIC_TOWN");
    s.visit_center("CELESTIC_TOWN_POKECENTER_1F");
    s.checkpoint("07.21", "To Veilstone City");
    s.go({"ROUTE_210_NORTH", "ROUTE_210_SOUTH", "ROUTE_215", "ROUTE_215_GATE_TO_VEILSTONE_CITY", "VEILSTONE_CITY"});
    s.visit_center("VEILSTONE_CITY_POKECENTER_1F");
}


}
}
