/*  Sinnoh Story Generator: Diamond and Pearl, Twinleaf Town to Jubilife City
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_diamond_00(Story& s){
    s.checkpoint("00.00", "New game: the names and the options");
    s.start_game();
    s.expect_map("TWINLEAF_TOWN_PLAYER_HOUSE_2F");
    s.checkpoint("00.01", "The bedroom, the rival and Lake Verity: the starter");
    s.go({"TWINLEAF_TOWN_PLAYER_HOUSE_1F", "TWINLEAF_TOWN"});
    s.trigger(2);                                       //  The rival runs out of his door
    s.go({"TWINLEAF_TOWN_RIVAL_HOUSE_1F", "TWINLEAF_TOWN_RIVAL_HOUSE_2F"});
    s.go({"TWINLEAF_TOWN_RIVAL_HOUSE_1F", "TWINLEAF_TOWN", "ROUTE_201"});
    s.trigger(2);                                       //  "Never go into tall grass"
    s.go("VERITY_LAKEFRONT");
    s.trigger(3);                                       //  The lake, the briefcase, the first battle
    s.expect_map("VERITY_LAKEFRONT");
    s.checkpoint("00.02", "Professor Rowan, Sandgem Town and the Pokedex");
    s.go("ROUTE_201");
    s.trigger(5);                                       //  The Professor, and home for the shoes
    s.go({"TWINLEAF_TOWN", "ROUTE_201"});
    s.talk(1);                                          //  The woman of the Poke Mart: a Potion
    s.go("SANDGEM_TOWN");
    s.answer(1);                                        //  No nickname
    s.trigger(2);
    s.expect_map("SANDGEM_TOWN_POKEMON_RESEARCH_LAB");
    s.go("SANDGEM_TOWN");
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
    s.trigger(2);                                       //  Our counterpart
    s.visit_center("JUBILIFE_CITY_POKECENTER_1F");
    s.checkpoint("00.06", "Jubilife City: the Trainers' School and the Poketch");
    s.go("TRAINERS_SCHOOL");
    s.talk(1);                                          //  The rival gets his Parcel
    s.expect_item("TOWN_MAP");
    s.go("JUBILIFE_CITY");
    s.trigger(17);                                      //  The president of the Poketch company
    s.talk(25);                                         //  His three clowns
    s.talk(28);
    s.talk(26);
    s.talk(24);
    s.visit_mart("JUBILIFE_CITY_MART", {{"POTION", 8}});
    s.visit_center("JUBILIFE_CITY_POKECENTER_1F");
}


}
}
