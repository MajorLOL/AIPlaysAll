/*  Sinnoh Story Generator: Platinum, Twinleaf Town to Jubilife City
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_platinum_00(Story& s){
    s.checkpoint("00.00", "New game: the names and the options");
    s.start_game();
    s.expect_map("TWINLEAF_TOWN_PLAYER_HOUSE_2F");
    s.checkpoint("00.01", "The bedroom, the rival and Route 201: the starter");
    s.trigger(7);                                       //  The rival comes up
    s.go({"TWINLEAF_TOWN_PLAYER_HOUSE_1F", "TWINLEAF_TOWN"});
    s.trigger(2);                                       //  He runs out of his door
    s.go({"TWINLEAF_TOWN_RIVAL_HOUSE_1F", "TWINLEAF_TOWN_RIVAL_HOUSE_2F"});
    s.go({"TWINLEAF_TOWN_RIVAL_HOUSE_1F", "TWINLEAF_TOWN", "ROUTE_201"});
    s.trigger(2);                                       //  Rowan and his assistant
    s.talk(12);                                         //  The briefcase, and the first battle
    s.checkpoint("00.02", "Lake Verity with the rival, Sandgem Town and the Pokedex");
    s.go({"TWINLEAF_TOWN", "ROUTE_201"});
    s.trigger(16);                                      //  He comes along
    s.go({"VERITY_LAKEFRONT", "LAKE_VERITY_LOW_WATER", "VERITY_LAKEFRONT", "ROUTE_201", "SANDGEM_TOWN"});
    s.answer(1);                                        //  No nickname
    s.trigger(2);
    s.go("SANDGEM_TOWN");
    s.teach_fighter("TM27");                            //  Return, from the Professor
    s.checkpoint("00.03", "Home to Mom with the news");
    s.go({"ROUTE_201", "TWINLEAF_TOWN", "TWINLEAF_TOWN_PLAYER_HOUSE_1F"});
    s.talk(0);
    s.expect_item("PARCEL");
    s.go({"TWINLEAF_TOWN", "ROUTE_201", "SANDGEM_TOWN"});
    s.visit_center("SANDGEM_TOWN_POKECENTER_1F");
    s.checkpoint("00.04", "Route 202: how to catch, a Bidoof, and training");
    s.go("ROUTE_202");
    s.trigger(6);                                       //  The lesson, and five balls
    s.catch_wild("BIDOOF");
    s.train("Route 202", {"SANDGEM_TOWN", "SANDGEM_TOWN_POKECENTER_1F"});
    s.go("SANDGEM_TOWN");
    s.visit_center("SANDGEM_TOWN_POKECENTER_1F");
    s.checkpoint("00.05", "Route 202 to Jubilife City");
    s.go("JUBILIFE_CITY");
    s.trigger(2);                                       //  Rowan's assistant, and Looker
    s.visit_center("JUBILIFE_CITY_POKECENTER_1F");
    s.checkpoint("00.06", "Jubilife City: the Trainers' School and the Poketch");
    s.go("TRAINERS_SCHOOL");
    s.talk(1);                                          //  The rival gets his Parcel
    s.expect_item("TOWN_MAP");
    s.go("JUBILIFE_CITY");
    s.trigger(17);                                      //  The president of the Poketch company
    s.talk(24);                                         //  His three clowns
    s.talk(25);
    s.talk(27);
    s.talk(23);
    s.visit_mart("JUBILIFE_CITY_MART", {{"POTION", 8}});
    s.visit_center("JUBILIFE_CITY_POKECENTER_1F");
}


}
}
