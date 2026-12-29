/*  Sinnoh Story Generator: chapter 00, Twinleaf Town to Jubilife City
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_chapter_00(Story& s){
    s.checkpoint("00.00", "New game: the intro and the settings");
    s.note("new game: the names, text fast, no Autosave");
    s.expect_map("TWINLEAF_TOWN_PLAYER_HOUSE_2F");

    s.checkpoint("00.01", "Bedroom to the Verity Lakefront");
    s.go({"TWINLEAF_TOWN_PLAYER_HOUSE_1F", "TWINLEAF_TOWN"});
    s.trigger(2);                                       //  Barry runs out of his door
    s.go({"TWINLEAF_TOWN_RIVAL_HOUSE_1F", "TWINLEAF_TOWN_RIVAL_HOUSE_2F"});
    s.go({"TWINLEAF_TOWN_RIVAL_HOUSE_1F", "TWINLEAF_TOWN"});
    s.go("ROUTE_201");
    s.trigger(2);                                       //  "Never go into tall grass"
    s.go("VERITY_LAKEFRONT");
    s.walk_local(17, 14);

    s.checkpoint("00.02", "Lake Verity: the starter and the Starly battle");
    s.trigger(3);
    s.expect_map("VERITY_LAKEFRONT");
    s.walk_local(17, 14);

    s.checkpoint("00.03", "Back to Sandgem: Rowan, Dawn and the Pokedex");
    s.go("ROUTE_201");
    s.trigger(5);                                       //  Rowan and Dawn, then home for the shoes
    s.go({"TWINLEAF_TOWN", "ROUTE_201", "SANDGEM_TOWN"});
    s.answer(1);                                        //  No nickname
    s.trigger(2);
    s.expect_map("SANDGEM_TOWN_POKEMON_RESEARCH_LAB");

    s.checkpoint("00.04", "Home to Mom, then Dawn's catching tutorial on Route 202");
    s.go({"SANDGEM_TOWN", "ROUTE_201", "TWINLEAF_TOWN", "TWINLEAF_TOWN_PLAYER_HOUSE_1F"});
    s.talk(0);
    s.expect_item("PARCEL");
    s.go({"TWINLEAF_TOWN", "ROUTE_201", "SANDGEM_TOWN", "ROUTE_202"});
    s.trigger(6);
    s.walk_local(19, 27);
    s.catch_one("BIDOOF");

    s.checkpoint("00.04b", "After the catch: train and heal in Sandgem");
    s.note("train in the grass of Route 202");
    s.go("SANDGEM_TOWN");
    s.visit_center("SANDGEM_TOWN_POKECENTER_1F");

    s.checkpoint("00.04c", "Poke Mart lady for Potions, back to Route 202's save spot");
    s.go("ROUTE_201");
    s.talk(1);                                          //  The Poke Mart lady
    s.expect_item("POTION");
    s.go({"SANDGEM_TOWN", "ROUTE_202"});
    s.walk_local(30, 24);

    s.checkpoint("00.04d", "Route 202's trainers, Dawn in Jubilife");
    s.go("JUBILIFE_CITY");
    s.trigger(2);

    s.checkpoint("00.05", "Jubilife: the Center, the Trainers' School and the Town Map");
    s.visit_center("JUBILIFE_CITY_POKECENTER_1F");
    s.go("TRAINERS_SCHOOL");
    s.talk(1);                                          //  Barry
    s.expect_item("TOWN_MAP");
    s.go("JUBILIFE_CITY");
    s.walk_local(40, 41);

    s.checkpoint("00.05b", "Jubilife: the president and the clowns' coupons");
    s.trigger(17);
    s.talk(25);
    s.talk(28);
    s.talk(26);

    s.checkpoint("00.05c", "Jubilife: the Poketch, up to the street east to Route 203");
    s.talk(24);
    s.walk_local(58, 22);
}


}
}
